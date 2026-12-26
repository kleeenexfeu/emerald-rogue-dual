"""Run compiled ARM trigger callbacks and compare all nine Dex lists with their query masks."""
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
