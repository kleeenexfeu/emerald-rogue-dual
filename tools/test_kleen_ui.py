"""Run compiled ARM trigger callbacks and compare all static Dex lists with their query masks."""
from pathlib import Path
from rogue_test_report import passed  # BUILD_WORKFLOW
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
passed("Five trigger buttons settled and hid after changing direction, battler and healthbox position.")  # BATTLE_BUTTON_SLIDE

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
passed("National Dex 1-9, exact order, species counts and all baked membership bits.")  # NATIONAL_DEX_LISTS

# Check the actual selection and species filter as well as the static tables.
# A correct mask alone cannot detect a second, stale generation cutoff.
init()
limits = (151, 251, 386, 493, 649, 721, 809, 905, 1025)
national = int(re.search(r"^#define POKEDEX_REGION_NATIONAL\s+(\d+)",
                         Path("include/constants/rogue_pokedex.h").read_text(), re.M)[1])
for gen, count in enumerate(limits, 1):
    call("RoguePokedex_SetDexVariant", variants[gen])
    assert call("RoguePokedex_GetDexRegion") == national
    assert call("RoguePokedex_GetDexGenLimit") == gen
    assert call("RoguePokedex_GetCurrentDexLimit") == count
    for number, name in enumerate(order, 1):
        if gen == 9:
            assert call("SpeciesToNationalPokedexNum", S(name)) == number, (number, name)
        assert bool(call("RoguePokedex_IsSpeciesEnabled", S(name))) == (number <= count), (gen, number, name)
passed("All 9,225 National Dex eligibility checks and 1,025 display numbers.")  # NATIONAL_DEX_LISTS

# Resolve the palette independently from the Mega species name, then
# compare the runtime address and compressed file for both shiny states.
# Deferred forms without dedicated art are not available in the lab.  # PREVIEW_ONLY_MEGAS
graphics = Path("src/data/graphics/pokemon.h").read_text()
palette_paths = dict(re.findall(r'(gMon(?:Shiny)?Palette_\w+)\[\] = INCBIN_U32\("([^"]+)"\)', graphics))
palette_names = {k[len("gMonPalette_"):].upper(): k[len("gMonPalette_"):]
                 for k in palette_paths if k.startswith("gMonPalette_")}
checked = set()
for label, species in ids.items():
    if not re.fullmatch(r"SPECIES_\w+_MEGA(?:_[XYZ])?", label):
        continue
    alias = label[8:].replace("MEOWSTIC_FEMALE", "MEOWSTIC").replace("MEOWSTIC_MALE", "MEOWSTIC")
    suffix = palette_names.get(alias.replace("_", ""))
    if not suffix:
        continue
    for shiny, prefix, filename in ((0, "gMonPalette_", "normal"), (1, "gMonShinyPalette_", "shiny")):
        symbol = prefix + suffix
        path = Path(palette_paths[symbol])
        assert path.name == filename + ".gbapal.lz", (label, path)
        expected = path.read_bytes()
        for gender in (0, 0xFE):
            addr = call("GetMonSpritePalFromSpecies", species, gender, shiny)
            assert addr == sym[symbol], (label, gender, shiny)
            assert U.mem_read(addr, len(expected)) == expected, label
    checked.add(species)
assert len(checked) == 84, len(checked)
passed("All 84 Mega forms with dedicated or shared Mega art passed both palette lookups.")  # TRANSFORMATION_GRAPHICS

# Transform a non-shiny Ditto into a shiny opponent and vice versa.  # TRANSFORMATION_GRAPHICS
# The opposing party slot that mirrors Ditto must not supply the color.
for shiny in (0, 1):
    init()
    w("gBattlersCount", 4)
    w("gBattleTypeFlags", 1, 4)
    mon(0, "DITTO", "LIMBER")
    mon(3, "GENGAR", "CURSED_BODY")
    w("gBattlerAttacker", 0)
    w("gBattlerTarget", 3)
    w("gBattlerPartyIndexes", 4, 2, 3 * 2)
    for party, index, name, color in (("gPlayerParty", 0, "DITTO", 1 - shiny),
                                      ("gEnemyParty", 0, "GENGAR", 1 - shiny),
                                      ("gEnemyParty", 4, "GENGAR", shiny)):
        w(party, color << 7, 1, index * 72 + 11)
        w(party, S(name), 2, index * 72 + 12)
    w("gBattlescriptCurrInstr", 0x2035000, 4)
    call("Cmd_transformdataexecution")
    assert r("gBattleMons", 2) == S("GENGAR")
    assert r("gDisableStructs", 1, 4) == shiny  # retained for sprite reload
passed("Transform records the chosen target's shiny state for both reload cases.")  # TRANSFORMATION_GRAPHICS
init()

# Both BG maps have 32x32 halfword capacity. Reject a larger decompressed
# tilemap even when its compressed file still fits comfortably in ROM.
dex_src = Path("src/rogue_pokedex.c").read_text()
templates = dex_src.split("sDiplomaBgTemplates[2] =", 1)[1].split("};", 1)[0]
assert re.findall(r"\.screenSize\s*=\s*(\d+)", templates) == ["0", "0"]
maps = re.findall(r'"(graphics/rogue_pokedex/[^"]+\.bin)\.lz"', dex_src)
assert maps and all(Path(name).stat().st_size <= 2048 for name in maps)
passed("Both Dex layers and the uncompressed page tilemaps fit one screen each.")  # DEX_PAGE_LAYOUT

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
passed(f"All {variant_count} Dex lists, membership masks and grid limits.")  # NATIONAL_DEX_LISTS DEX_PAGE_LAYOUT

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
passed("Title and detail windows are separate and the portrait area is clear.")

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
passed(f"All ability names ({wrapped} wrapped) and {len(data)} species labels fit.")  # DEX_PAGE_LAYOUT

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
passed(f"Level and tutor lists for {len(data)} species and {last_move} move labels.")

# These IDs are part of saved runs. Verify the compiled roster and the
# spectator palettes, including builds in which the debug pair is present.  # TRAINER_ID_STABILITY
init()
leaders, route_ids = set(), []
for index in range(1, r("gRogueTrainerCount", 2)):
    trainer = sym["gRogueTrainers"] + 56 * index
    flags, gfx = r(trainer, 4, 12), r(trainer, 2, 16)
    if index == 7:
        assert gfx == 326 and flags & 1  # Misty
    if flags & 16:
        leaders.add(index)
    if flags & 4:
        route_ids.append(index)
        slot = r(call("GetObjectEventGraphicsInfo", gfx), 1, 12) & 15
        assert 2 <= slot <= 5, (index, gfx, slot)
assert leaders == {201, 223, 244, 265, 288, 309}
assert leaders.isdisjoint({i + 2 for i in leaders})
assert 172 in route_ids
passed(f"Stable gym IDs and palettes for {len(route_ids)} route trainers.")

if "sPokemonDebugWindowTemplate" in sym:
    # Validate both the tile data allocations and their on-screen rectangles.
    # Near the field, only the follower needs three extra rows above the footer.
    tiles, occupied, footer = {0}, set(), set()
    windows = []
    for i in range(4):
        ptr = sym["sPokemonDebugWindowTemplate"] + i * 8
        bg, x, y, width, height, pal, base = struct.unpack("<6BH", U.mem_read(ptr, 8))
        assert bg == 0 and pal == 15 and x + width <= 30 and y + height <= 20
        allocation = range(base, base + width * height)
        assert tiles.isdisjoint(allocation) and allocation.stop <= 512
        tiles.update(allocation)
        cells = {(x + a, y + b) for a in range(width) for b in range(height)}
        assert occupied.isdisjoint(cells)
        occupied.update(cells)
        windows.append((x, y, width, height))
        if i in (2, 3):
            footer.update(cells)
    assert r(ptr + 8) == 255  # DUMMY_WIN_TEMPLATE
    assert windows[1] == (0, 0, 17, 4) and windows[0] == (0, 4, 17, 3)
    assert windows[3] == (21, 11, 9, 9)
    assert footer == {(x, y) for x in range(30) for y in range(11 if x >= 21 else 14, 20)}
    for label, count, stride in (("gFrontAnimNames", 154, 34), ("gBackAnimNames", 26, 24)):
        for i in range(count):
            ptr = sym[label] + i * stride
            assert 255 in U.mem_read(ptr, stride), (label, i)
            assert 49 + call("GetStringWidth", 0, ptr, 0) <= windows[2][2] * 8 - 4, (label, i)
    passed("Sprite viewer index, footer, tile allocations and animation labels.")  # ANIMATION_LAB_CONTROLS SPRITE_VIEWER_CONTROLS

# Exercise the compiled preview when emitted as a separate function. Stand in
# for sprite allocation and hardware transfers only. Let the viewer choose
# the position, scale and field variable, which caused the original regression.
if "CreateFollowerPreview" in sym:
    init()
    preview, sprite = 0x02001000, sym["gSprites"] + 68 * 5
    window = sym["gWindows"] + 3 * 12
    U.mem_write(window, bytes(U.mem_read(sym["sPokemonDebugWindowTemplate"] + 24, 8)))
    w(window + 8, 0x02004000, 4)
    centers = []

    def preview_io(uc, pc, size, user):
        if pc == sym["CreateObjectGraphicsSprite"]:
            centers.append((uc.reg_read(UC_ARM_REG_R2), uc.reg_read(UC_ARM_REG_R3)))
            uc.reg_write(UC_ARM_REG_R0, 5)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [U.hook_add(UC_HOOK_CODE, preview_io, None, sym[name], sym[name])
             for name in ("CreateObjectGraphicsSprite", "FillWindowPixelBuffer", "CopyWindowToVram")]
    call("FollowMon_SetGraphics", 0, S("PIKACHU"), 1)
    original = call("FollowMon_GetGraphics", 0)
    for name in ("RESHIRAM", "ZEKROM", "KYUREM", "KYUREM_WHITE", "KYUREM_BLACK", "KYUREM_COMPLETE", "BULBASAUR"):
        for shiny in (0, 1):
            U.mem_write(preview, bytes(96))
            w(preview, S(name), 2)
            w(preview + 9, shiny)
            U.mem_write(sprite, bytes(68))
            w(sprite + 66, 0x80)  # initial field subsprite mode
            centers.clear()
            call("CreateFollowerPreview", preview)
            assert centers == [(204, 124)] and r(preview + 7) == 5, (name, shiny)
            assert r(sprite + 1) & 3 == 0, (name, "affine scaling")
            assert r(sprite + 66) & 0xC0 == 0, (name, "split frame")
            assert call("FollowMon_GetGraphics", 0) == original
    for hook in hooks:
        U.hook_del(hook)
    passed("Native follower scale, placement and field restoration passed for 14 previews.")


# Kleen | Trace the actual right-hand Fight panel for preview, execution
# and reversion. Two base moves turn into the same Max Move with distinct
# power. Neither the last executed attack nor the Z preview is authoritative.
def check_max_panel():
    init()
    call("InitHeap", 0x2019000, 0x10000)
    w("gBattleSpritesDataPtr", 0x2021200, 4)
    w(0x2021200, 0x2021300, 4)
    call("SetDefaultFontsPointer")
    call("UpdateBagItemsPointers")
    assert call("AddBagItem", 716, 1)  # Dynamax Band
    w(r("gSaveBlockPlayerPtr", 4) + 3272, 3 << 3, 4)  # Gimmick Battles: All
    mon(0, "RAYQUAZA", "AIR_LOCK")
    moves = [M(name) for name in ("DRAGON_ASCENT", "AIR_SLASH", "PROTECT", "SLUDGE_BOMB")]
    pp = [5, 15, 10, 10]
    info = r("gBattleResources", 4) + 8 * 4 + 4  # bufferA[0] + 4
    U.mem_write(info, struct.pack("<4H8B", *moves, *pp, *pp))
    U.mem_write(sym["gBattleMons"] + 12, struct.pack("<4H", *moves))
    U.mem_write(sym["gBattleMons"] + 37, bytes(pp))
    printed = {}
    ordinary = []

    def capture(uc, pc, size, data):
        if pc == sym["AddTextPrinterParameterized3"]:
            x, y = uc.reg_read(UC_ARM_REG_R2), uc.reg_read(UC_ARM_REG_R3)
            address = r(uc.reg_read(UC_ARM_REG_SP) + 8, 4)
            assert uc.reg_read(UC_ARM_REG_R0) == 11  # B_WIN_SWITCH_PROMPT
            printed[x, y] = bytes(uc.mem_read(address, 64)).split(b"\xff")[0]
        if pc == sym["BattlePutTextOnWindow"]:
            ordinary.append(uc.reg_read(UC_ARM_REG_R1))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [U.hook_add(UC_HOOK_CODE, capture, begin=sym[name], end=sym[name])
             for name in ("PutWindowTilemap", "FillWindowPixelBuffer", "CopyWindowToVram",
                          "BattlePutTextOnWindow", "AddTextPrinterParameterized3")]
    U.ctl_flush_tb()
    cursor = 0x2021000
    for stage in ("normal", "preview", "cancel", "active", "expired"):
        if stage in ("preview", "cancel"):
            assert call("UpdateMoveGimmickMenu", 0, 8, cursor, 8) == 3  # START
        elif stage == "active":
            call("PrepareBattlerForDynamax", 0)
        elif stage == "expired":
            call("UndoDynamax", 0)
        for slot, power in enumerate((140, 130, 0, 90)):
            printed.clear()
            ordinary.clear()
            w("gMoveSelectionCursor", slot)
            call("MoveSelectionDisplayMoveType", 0)
            if stage not in ("preview", "active"):
                assert not printed and ordinary == [7, 10], (stage, ordinary)
                continue
            assert not ordinary and len(printed) == 5
            number = next(t for (x, y), t in printed.items() if y == 10 and x)
            expected = bytes(0xA1 + int(c) for c in str(power)) if power else b"\xae"
            assert number == expected, (stage, slot, number, expected)
            assert b"\xba" in printed[36, 0] and printed[0, 20]
    for hook in hooks:
        U.hook_del(hook)
    passed("Fight shows slot-specific Max power, Max Guard, PP and matchups only in preview and active Max.")


check_max_panel()


# Kleen | Exercise the compiled player controller that receives switchinanim.
# Skip only the sprite work. A transformation resends the same Pokémon,
# while an actual replacement must still open Fight on the first move.
def check_max_sendout():
    init()
    call("InitHeap", 0x2019000, 0x10000)
    w("gBattleSpritesDataPtr", 0x2021200, 4)
    w(0x2021200, 0x2021300, 4)
    mon(0, "HERACROSS", "GUTS")
    moves = [M(move) for move in ("TACKLE", "PROTECT", "BRICK_BREAK", "CLOSE_COMBAT")]
    U.mem_write(sym["gBattleMons"] + 12, struct.pack("<4H", *moves))
    w("gMoveSelectionCursor", 3)
    w("gMoveSelectionCursor", 2, 1, 2)
    call("PrepareBattlerForDynamax", 0)
    assert call("GetMaxMoveForSelection", 0, moves[3]) == M("MAX_KNUCKLE")
    assert call("GetMaxMovePower", moves[3], M("MAX_KNUCKLE")) == 95
    sent = []

    def skip_animation(uc, pc, size, data):
        sent.append(uc.reg_read(UC_ARM_REG_R0))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    pc = sym["BtlController_HandleSwitchInAnim"]
    hook = U.hook_add(UC_HOOK_CODE, skip_animation, begin=pc, end=pc)
    U.ctl_flush_tb()
    try:
        call("PlayerHandleSwitchInAnim", 0)
        assert r("gMoveSelectionCursor") == 3
        call("UndoDynamax", 0)
        assert r("gMoveSelectionCursor") == 3
        call("PlayerHandleSwitchInAnim", 0)
        assert r("gMoveSelectionCursor") == 0
        assert r("gMoveSelectionCursor", 1, 2) == 2 and sent == [0, 0]
    finally:
        U.hook_del(hook)
    passed("Dynamax keeps Close Combat in slot four at 95 power. Only a switch resets the cursor.")


check_max_sendout()


# Kleen | Reordering during Encore is possible while a gimmick is available.
def check_gimmick_reorder():
    init()
    call("InitHeap", 0x2019000, 0x10000)
    call("UpdateBagItemsPointers")
    assert call("AddBagItem", 716, 1)
    w(r("gSaveBlockPlayerPtr", 4) + 3272, 3 << 3, 4)
    assert call("CanDynamax", 0)

    def skip_io(uc, pc, size, data):
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [U.hook_add(UC_HOOK_CODE, skip_io, begin=sym[name], end=sym[name])
             for name in ("BattlePutTextOnWindow", "PlaySE", "CopyToBgTilemapBufferRect_ChangePalette",
                          "CopyBgTilemapBufferToVram", "CpuSet")]
    U.ctl_flush_tb()
    choices = r("gBattleResources", 4) + 36
    moves = [M(n) for n in ("FLAMETHROWER", "LAST_RESORT", "PROTECT", "AIR_SLASH")]
    U.mem_write(choices, struct.pack("<4H8B", *moves, 1, 2, 3, 4, 15, 5, 10, 15))
    U.mem_write(sym["gBattleMons"] + 12, struct.pack("<4H", *moves))
    U.mem_write(sym["gBattleMons"] + 37, bytes([1, 2, 3, 4]))
    state = sym["gDisableStructs"]
    w(state + 14, moves[0], 2)  # encoredMove, slot 0
    w(state + 24, 2 << 4)       # encoreTimer
    w(state + 32, 9 << 2)       # mimickedMoves, slots 0 and 3
    w(state + 43, 13 << 4)      # usedMoves, all except Last Resort
    for key, locked in ((2, 0), (1, 1), (4, 0)):  # B cancels, A swaps, SELECT swaps back
        w("gMoveSelectionCursor", 1)
        w("gMultiUsePlayerCursor", 0)
        w("gMain", key, 2, 0x2E)
        call("HandleMoveSwitching", 0)
        assert r(state + 23) == locked and r(state + 24) == 2 << 4
        assert r("gBattleMons", 2, 12 + 2 * locked) == moves[0]
        assert r("gBattleMons", 1, 37 + locked) == 1
        assert (r(state + 32) >> 2) & 15 == (8 | (1 << locked))
        w("gCurrMovePos", 1 - locked)
        assert call("CanUseLastResort", 0)
    passed("SELECT and cancel preserve Encore, copied slots, PP and Last Resort history.")

    # The 1/1 Z preview always has the full palette. Cancelling restores
    # low base PP independently of which move slot the cursor occupies.
    for slot in range(4):
        w("gMoveSelectionCursor", slot)
        w(choices + 8 + slot, 1)
        w(choices + 12 + slot, 15)
        for key, pp in ((8, 1), (2, 15)):
            assert call("UpdateMoveGimmickMenu", 0, 4, 0x2021000, key) == 3
            call("SetPpNumbersPaletteInMoveSelection", 0)
            color = call("GetCurrentPpToMaxPpState", 1, pp)
            assert r("gPlttBufferUnfaded", 2, 2 * (5 * 16 + 12)) == r("gPPTextPalette", 2, 4 * color)
    for hook in hooks:
        U.hook_del(hook)
    passed("Z previews use full PP colors in every slot and B restores the original colors.")


check_gimmick_reorder()


def check_revelation_dance_preview():
    fields = re.findall(r"^\s*(MON_DATA_\w+),", Path("include/pokemon.h").read_text(), re.M)
    fire, water, stellar = 10, 11, 19
    dance = M("REVELATION_DANCE")
    for tera, expected in ((water, water), (stellar, fire)):
        init()
        mon(0, "ORICORIO", "DANCER", fire)
        w("gBattleMons", 2, 1, 35)  # Flying secondary type
        w("gBattleMons", 0, 2, 70)  # no innate conversion
        w(0x3006000, tera, 4)
        call("SetMonData", sym["gPlayerParty"], fields.index("MON_DATA_TERA_TYPE"), 0x3006000)
        assert call("GetBattlerTeraType", 0) == tera
        assert call("GetMoveDisplayTyping", 0, dance) == fire
        assert call("GetMaxMoveForSelection", 0, dance) == M("MAX_FLARE")
        for preview in (expected, fire):  # START to preview, START again to cancel
            assert call("UpdateMoveGimmickMenu", 0, 16, 0x2021000, 8) == 3
            assert call("GetMoveDisplayTyping", 0, dance) == preview
            assert not call("IsTerastallized", 0)
        call("PrepareBattlerForTera", 0)
        assert call("IsTerastallized", 0)
        assert call("GetMoveDisplayTyping", 0, dance) == expected
    passed("Revelation Dance follows Tera preview, cancellation and activation, including Stellar.")


check_revelation_dance_preview()
