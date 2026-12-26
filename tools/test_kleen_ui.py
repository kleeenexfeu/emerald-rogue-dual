"""Run compiled ARM trigger callbacks and compare all static Dex lists with their query masks."""
from pathlib import Path
exec(Path("tools/test_dual_abilities.py").read_text().split("def innate(")[0])

init()
icon = sym["gSprites"] + 68 * 5
for callback in ("SpriteCb_MegaTrigger", "SpriteCb_BurstTrigger", "SpriteCB_ZMoveTrigger",
                 "SpriteCb_TeraTrigger", "SpriteCb_DynamaxTrigger"):
    z = callback == "SpriteCB_ZMoveTrigger"
    for doubles in (False, True):
        w("gBattleTypeFlags", int(doubles), 4)
        U.mem_write(icon, bytes(68))
        w("gHealthboxSpriteIds", 1)
        w("gHealthboxSpriteIds", 2, 1, 2)
        for frame in range(64):
            battler = 2 if doubles and frame >= 7 else 0
            box = sym["gSprites"] + 68 * (1 if battler == 0 else 2)
            x, y = (180, 90) if frame < 7 or frame >= 28 else (118, 64)
            w(icon + 46, battler, 2)
            w(icon + 48, int(9 <= frame < 13), 2)
            U.mem_write(box + 32, struct.pack("<hhhh", x, y, -3, 5))
            call(callback, icon)
            xx, yy, dx, dy = struct.unpack("<hhhh", U.mem_read(icon + 32, 8))
            assert 15 <= x - xx <= (29 if z else 30)
            assert (yy, dx, dy) == (y + (4 if doubles else 10 if z else 11), -3, 5)
            if frame >= 32:
                assert x - xx == (29 if z else 30)
        w(icon + 48, 1, 2)
        for frame in range(14 if z else 15):
            finished = call("UpdateBattleTriggerSlide", icon, int(z))
            assert bool(finished) == (frame == (13 if z else 14))
        assert r(icon + 32, 2) == x - 15
print("Five trigger buttons settled and hid after changing direction, battler and healthbox position.")

dex = Path("include/constants/pokedex.h").read_text()
order = re.findall(r"^\s*NATIONAL_DEX_(\w+),", dex, re.M)[1:1026]
flags = sym["gRogueBake_PokedexVariantBitFlags"]
variants = {int(g): int(i) for g, i in re.findall(
    r"^#define POKEDEX_VARIANT_NATIONAL_GEN(\d+)\s+(\d+)",
    Path("include/constants/rogue_pokedex.h").read_text(), re.M)}
# The ARM build includes expansion species. Derive row length from the linked
# arrays so additional regional variants cannot silently shift our reads.
sizes = {name: int(n, 16) for n, name in re.findall(
    r"^[0-9a-f]+ ([0-9a-f]+) [A-Za-z] (gPokedexVariants|gRogueBake_PokedexVariantBitFlags)$",
    run(["arm-none-eabi-nm", "-S", "emeraldrogue.elf"]), re.M)}
variant_count, remainder = divmod(sizes["gPokedexVariants"], 12)
assert not remainder and variant_count > max(variants.values())
stride, remainder = divmod(sizes["gRogueBake_PokedexVariantBitFlags"], variant_count)
assert not remainder and stride > 0
for gen, count in enumerate([151, 251, 386, 493, 649, 721, 809, 905, 1025], 1):
    index = variants[gen]
    entry = sym["gPokedexVariants"] + 12 * index
    assert (r(entry + 8, 2), r(entry + 10)) == (count, gen), gen
    expected = [S(name) for name in order[:count]]
    assert list(struct.unpack(f"<{count}H", U.mem_read(r(entry + 4, 4), count * 2))) == expected
    mask = bytearray(stride)
    for species in expected:
        mask[species // 8] |= 1 << (species % 8)
    assert U.mem_read(flags + index * stride, stride) == mask, gen
print("National Dex 1-9, exact order, species counts and all baked membership bits passed.")

# Both BG maps have 32x32 halfword capacity. Reject a larger decompressed
# tilemap even when its compressed file still fits comfortably in ROM.
dex_src = Path("src/rogue_pokedex.c").read_text()
templates = dex_src.split("sDiplomaBgTemplates[2] =", 1)[1].split("};", 1)[0]
assert re.findall(r"\.screenSize\s*=\s*(\d+)", templates) == ["0", "0"]
maps = re.findall(r'"(graphics/rogue_pokedex/[^"]+\.bin)\.lz"', dex_src)
assert maps and all(Path(name).stat().st_size <= 2048 for name in maps)
print("Both Dex layers and the uncompressed page tilemaps fit one screen each.")

# Compare every regional list to the baked bits, then scroll through the
# compiled page-count function. A partially filled final row still counts.
init()
for index in range(variant_count):
    entry = sym["gPokedexVariants"] + 12 * index
    count = r(entry + 8, 2)
    assert count > 0
    mask = bytearray(stride)
    for species, in struct.iter_unpack("<H", U.mem_read(r(entry + 4, 4), count * 2)):
        assert 0 < species < ids["SPECIES_EGG"], (index, species)
        mask[species // 8] |= 1 << (species % 8)
    assert U.mem_read(flags + index * stride, stride) == mask, index
    call("RoguePokedex_SetDexVariant", index)
    assert call("RoguePokedex_GetDexVariant") == index
    assert call("Overview_GetMaxScrollAmount") == max(0, (count + 6) // 7 - 4), index
print(f"All {variant_count} Dex lists, membership masks and grid limits passed.")

# Title counters and variant text used to occupy tiles behind the portrait.
for template, windows in (("sTitleWinTemplates", 2), ("sMonEntryWinTemplates", 3)):
    occupied, blocks = set(), set()
    for i in range(windows):
        bg, x, y, width, height, palette, base = struct.unpack(
            "<6BH", U.mem_read(sym[template] + i * 8, 8))
        cells = {(x + a, y + b) for a in range(width) for b in range(height)}
        tiles = set(range(base, base + width * height))
        assert bg == 0 and x + width <= 30 and y + height <= 20
        assert occupied.isdisjoint(cells) and blocks.isdisjoint(tiles)
        occupied.update(cells)
        blocks.update(tiles)
    assert r(sym[template] + 8 * windows) == 255
    if template == "sMonEntryWinTemplates":
        assert not any(x < 12 and 3 <= y < 13 for x, y in occupied)
print("Title and detail windows are separate and the portrait area is clear.")

# Intercept the printer to measure both lines before the temporary string
# leaves the ARM stack. Check the lowest possible row for the third ability.
call("SetDefaultFontsPointer")
def capture_line(uc, pc, size, user):
    ptr = r(uc.reg_read(UC_ARM_REG_SP) + 16, 4)
    line = bytes(uc.mem_read(ptr, 17)).split(b"\xff", 1)[0]
    lines.append((uc.reg_read(UC_ARM_REG_R1), uc.reg_read(UC_ARM_REG_R2),
                  uc.reg_read(UC_ARM_REG_R3), line))
    uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

printer = sym["AddTextPrinterParameterized4"]
hook = U.hook_add(UC_HOOK_CODE, capture_line, None, printer, printer)
wrapped = 0
for ability in range(1, ids["ABILITIES_COUNT_ROGUE"]):
    lines = []
    pos = sym["gAbilityNames"] + ability * 17
    next_row = call("PrintDexAbility", pos, 6, 0x02001000)
    assert 1 <= len(lines) <= 2 and next_row == 6 + len(lines)
    wrapped += len(lines) == 2
    for i, (font, x, y, line) in enumerate(lines):
        U.mem_write(0x02001010, line + b"\xff")
        assert x == 4 and y == 97 + i * 16
        assert line and call("GetStringWidth", font, 0x02001010, 0) <= 63, abilities[ability]
U.hook_del(hook)
for species in data:
    name = call("RoguePokedex_GetSpeciesName", species)
    assert call("GetStringWidth", 7, name, 0) <= 52, species
print(f"All ability names ({wrapped} wrapped) and {len(data)} species labels fit.")

# The Dex reads each compiled learnset until MOVE_NONE. The TM and TR flags
# share a query buffer, with the TR indices starting at MOVE_QUERY_OFFSET.
query_offset = int(re.search(r"#define MOVE_QUERY_OFFSET (\d+)", dex_src)[1])
last_move = ids["MOVE_SWIRLING_BLADE"]
for species in data:
    profile = sym["gRoguePokemonProfiles"] + 16 * species
    level, tutor = struct.unpack("<II", U.mem_read(profile + 4, 8))
    for pos, stride in ((level, 4), (tutor, 2)):
        assert 0x08000000 <= pos < 0x08000000 + len(newrom), species
        for index in range(query_offset + 1):
            move = struct.unpack_from("<H", newrom, pos - 0x08000000 + index * stride)[0]
            if not move:
                break
            assert move <= last_move, (species, move)
        else:
            raise AssertionError((species, "unterminated or oversized list"))
# Unique has the widest source label in the 12-character move-name build.
for move in range(1, last_move + 1):
    call("StringCopy", sym["gStringVar1"], sym["gMoveNames"] + move * 13)
    call("StringExpandPlaceholders", sym["gStringVar3"], sym["gText_PokedexMovesCustom"])
    assert call("GetStringWidth", 7, sym["gStringVar3"], 0) <= 132, move
print(f"Level and tutor lists for {len(data)} species and {last_move} move labels passed.")
