"""Regression checks for the supplied ARM release build. Run from project root.
Requires Python 3, Unicorn 2 and GNU Arm Embedded tools on PATH.
The harness supplies RAM fixtures. It skips visual and wait commands, and
does not emulate the full game loop. Structure offsets are specific to this fork.
"""

import re, subprocess, struct  # DUAL_ABILITY_LOGIC
from pathlib import Path


def run(args, **kw):
    return subprocess.check_output(args, text=True, **kw)


headers = ["species", "abilities", "moves"]
names = sorted(
    {
        n
        for h in headers
        for n in re.findall(
            r"^#define ((?:SPECIES|MOVE|ABILITY|ABILITIES)_\w+)\s",
            Path("include/constants/" + h + ".h").read_text(),
            re.M,
        )
    }
)
lines = ['#include "constants/' + h + '.h"' for h in headers] + [
    "ID_" + n + " " + n for n in names
]
constants = run(
    ["arm-none-eabi-gcc", "-E", "-P", "-Iinclude", "-x", "c", "-"],
    input="\n".join(lines) + "\n",
)
# Expanded form IDs can be nested sums such as ((1525 + 49) + 1).
# Keep parsing restricted to decimal addition.
ids = {
    a: sum(map(int, b.replace("(", "").replace(")", "").split("+")))
    for a, b in re.findall(r"^ID_(\w+) ([ 0-9+()]+)$", constants, re.M)
}
abilities = {k: n[8:] for n, k in ids.items() if n.startswith("ABILITY_")}
newrom = Path("emeraldrogue.gba").read_bytes()
symbols = run(["arm-none-eabi-nm", "-S", "emeraldrogue.elf"]).splitlines()
sym = {}
species_bytes = None
for line in symbols:
    fields = line.split()
    if len(fields) >= 3:
        sym[fields[-1]] = int(fields[0], 16)
        if len(fields) == 4 and fields[-1] == "gSpeciesInfo":
            species_bytes = int(fields[1], 16)

# Kleen | The ROM table includes SPECIES_NONE at index zero and a final
# SPECIES_EGG row. Derive the row size from the linked array. Adding the
# idle pointer grew each record from 152 to 156 bytes. The old stride
# read the wrong abilities for Palpitoad and treated an empty form as a
# real Pokédex entry. All suites using this table need the same stride.
assert species_bytes, "Missing gSpeciesInfo size in emeraldrogue.elf"
species_stride, remainder = divmod(species_bytes, ids["SPECIES_EGG"] + 1)
species_base = sym["gSpeciesInfo"] - 0x08000000
ability_offset = 24  # struct SpeciesInfo.abilities in include/pokemon.h
ability_slots = struct.Struct("<HHH")
assert not remainder and species_stride % 4 == 0 and species_stride >= ability_offset + ability_slots.size, (
    "Unexpected gSpeciesInfo layout", species_bytes, ids["SPECIES_EGG"])
assert 0 <= species_base <= len(newrom) - species_bytes, "Species table outside ROM"

# Unused form IDs have zero base HP. Read each row's own first byte
# before accessing the three main ability slots in its common prefix.
data = {}
for k in range(1, ids["SPECIES_EGG"]):
    offset = species_base + k * species_stride
    if newrom[offset]:
        data[k] = [x for x in ability_slots.unpack_from(newrom, offset + ability_offset) if x]

from unicorn import *
from unicorn.arm_const import *

U = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
for a, size in [
    (0x2000000, 0x40000),
    (0x3000000, 0x8000),
    (0x4000000, 0x1000),
    # Debug ROMs write mGBA messages to the extended I/O registers.
    (0x4FFF000, 0x1000),
    (0x8000000, 0x2000000),
]:
    U.mem_map(a, size)
U.mem_write(0x8000000, newrom)


def w(n, x, size=1, d=0):
    U.mem_write(sym.get(n, n) + d, x.to_bytes(size, "little"))


def r(n, size=1, d=0):
    return int.from_bytes(U.mem_read(sym.get(n, n) + d, size), "little")


def call(n, *args):
    if n == "GetMonData2" and n not in sym:
        n, args = "GetMonData", (*args, 0)
    sp = 0x3007800
    U.reg_write(UC_ARM_REG_SP, sp)
    U.reg_write(UC_ARM_REG_LR, 0x3007001)
    for i, a in enumerate(args):
        if i < 4:
            U.reg_write(UC_ARM_REG_R0 + i, a)
        else:
            w(sp + (i - 4) * 4, a, 4)
    try:
        U.emu_start(
            sym[n] | 1,
            0x3007000,
            count=(
                5000000
                if n
                in (
                    # Full-width 240x48 text render, including custom overflow.
                    "StartMoveScroll",
                    "UpdateMoveScroll",
                    "RemoveBagItem",
                    "Task_AbilityPatch",
                    "Task_MaxMushroom",
                    "RogueGift_CreateDynamicMonId",
                    "RogueGift_CreateMon",
                )
                else 300000
            ),
        )
    except UcError:
        print(
            n,
            args,
            "failed at",
            hex(U.reg_read(UC_ARM_REG_PC)),
            hex(U.reg_read(UC_ARM_REG_LR)),
        )
        raise
    assert U.reg_read(UC_ARM_REG_PC) == 0x3007000, n
    return U.reg_read(UC_ARM_REG_R0)


def bad(uc, access, address, size, value, user_data):
    print("bad address", hex(address))
    return False


U.hook_add(UC_HOOK_MEM_INVALID, bad)


def mon(slot, s, ab, typ=0):
    a = sym["gBattleMons"] + 96 * slot
    w(a, ids["SPECIES_" + s], 2)
    # This fixture represents an already unlocked battler.
    w(a + 70, call("GetSpeciesInnate", S(s)), 2)
    w(a + 32, ids["ABILITY_" + ab], 2)
    for i in [2, 4, 6, 8, 10, 42, 46]:
        w(a + i, 100, 2)
    U.mem_write(a + 24, b"\6" * 8)
    w(a + 34, typ)
    w(a + 35, typ)
    w(a + 36, 9)  # TYPE_MYSTERY is the empty third type on the field.
    w(a + 44, 50)


def init():
    base = sym["sSpeciesInnates"]
    U.mem_write(base, newrom[base - 0x8000000 : base - 0x8000000 + 2 * ids["SPECIES_EGG"]])
    U.mem_write(0x2000000, bytes(0x40000))
    U.mem_write(0x3000000, bytes(0x8000))
    for n, a in [
        ("gBattleStruct", 0x2001000),
        ("gBattleResources", 0x2004000),
        ("gSaveBlockPcPtr", sym["gSaveBlockPc"]),
        ("gSaveBlockWorldPtr", 0x200E000),
        ("gSaveBlockPlayerPtr", 0x2014000),
    ]:
        w(n, a, 4)
    call("SaveBlockRogue_UpdatePointers")
    # BattleResources starts with flags now. The old base pointer is gone.
    for i in range(8):
        w(0x2004000 + i * 4, 0x2006400 + 0x400 * i, 4)
    w("gBattlersCount", 2)
    w("gBattlerTarget", 1)
    for a in ("gBattlerPositions", "gBattlerByTurnOrder"):
        w(a, 0x03020100, 4)
    mon(0, "CHARMANDER", "BLAZE")
    # Start with a locked attacker so Turboblaze cannot suppress the very  # PERSONAL_SUN
    # defenses being tested. Tests of active innates opt in via mon()/innate().  # DUAL_ABILITY_LOGIC
    w("gBattleMons", 0, 2, 70)
    mon(1, "SQUIRTLE", "TORRENT")
    w("gCurrentMove", ids["MOVE_TACKLE"], 2)


A = lambda n: ids["ABILITY_" + n]
S = lambda n: ids["SPECIES_" + n]
M = lambda n: ids["MOVE_" + n]


from rogue_test_report import passed  # BUILD_WORKFLOW


def innate(n, ab):  # DUAL_ABILITY_LOGIC
    w("sSpeciesInnates", A(ab), 2, S(n) * 2)
    for slot in range(4):
        addr = sym["gBattleMons"] + 96 * slot
        if r(addr, 2) == S(n):
            w(addr + 70, call("GetSpeciesInnate", S(n)), 2)


def damage(n, t=0):
    return call(
        "CalculateMoveDamageVars",
        M(n),
        0,
        1,
        t,
        0,
        4096,
        0,
        0,
        0,
        0,
        call("GetBattlerAbility", 0),
        call("GetBattlerAbility", 1),
    )


def test_gmax_forms():
    # Kleen | The test cartridge skips the player factor requirement.
    # Run every form on the normal ROM, including the preview and reversion.
    attacks = dict(GRASS="VINE_WHIP", WATER="WATER_GUN", FIRE="EMBER", BUG="BUG_BITE",
                   ELECTRIC="THUNDER_SHOCK", NORMAL="TACKLE", FIGHTING="LOW_KICK",
                   GHOST="SHADOW_BALL", ICE="ICE_BEAM", POISON="SLUDGE", STEEL="IRON_HEAD",
                   FLYING="GUST", PSYCHIC="PSYCHIC", ROCK="ROCK_THROW", GROUND="EARTHQUAKE",
                   FAIRY="MOONBLAST", DARK="BITE", DRAGON="DRAGON_CLAW")
    entries = re.findall(r"{SPECIES_(\w+)_GIGANTAMAX,\s*TYPE_(\w+),\s*MOVE_(G_MAX_\w+)}",
                         Path("src/battle_dynamax.c").read_text())
    assert len({name for name, _, _ in entries}) == len(entries) == 34
    p = sym["gPlayerParty"]
    for name, element, special in entries:
        base, giant = S(name), S(name + "_GIGANTAMAX")
        for mode in ("none", "factor", "mastery"):
            init()
            call("InitHeap", 0x2019000, 0x10000)
            call("ClearBag")
            assert call("AddBagItem", 716, 1)  # Dynamax Band
            call("CreateMon", p, base, 50, 31, 1, 123, 1, 0)
            mon(0, name, abilities[data[base][0]])
            w("gBattleMons", 0, 2, 70)  # Innate locked
            if mode == "factor":
                w(0x3005000, 1)
                call("SetMonData", p, 67, 0x3005000)
            elif mode == "mastery":
                call("RogueQuest_SetMonMasteryFlag", base)
            attack = M(attacks[element])
            available = mode != "none"
            preview = call("GetMaxMoveForSelection", 0, attack)
            assert (preview == M(special)) == available, (name, mode, preview)
            assert call("Rogue_GetGmaxStatus", base, mode == "factor") == {"none": 1, "factor": 2, "mastery": 3}[mode], (name, mode)
            # Entering Max clears the sprite's substitute flag.
            w("gBattleSpritesDataPtr", 0x2009000, 4)
            w(0x2009000, 0x2009040, 4)
            call("PrepareBattlerForDynamax", 0)
            target = giant if available else base
            assert r("gBattleMons", 2) == call("GetMonData2", p, 8) == target, (name, mode)
            assert call("GetMaxMove", 0, attack) == preview, (name, mode)
            call("UndoDynamax", 0)
            assert r("gBattleMons", 2) == call("GetMonData2", p, 8) == base, (name, mode)
            assert call("GetMonData2", p, 67) == (mode == "factor"), (name, mode)
    passed("All 34 G-Max forms preview, transform and revert with individual, mastery and ordinary Max rules")

    # A player-controlled second slot still needs its own unlock. A guest
    # trainer uses the same access rule as an opposing trainer.
    init()
    call("InitHeap", 0x2019000, 0x10000)
    call("ClearBag")
    assert call("AddBagItem", 716, 1)
    w("gBattlersCount", 4)
    mon(2, "CHARIZARD", "BLAZE")
    w("gBattleTypeFlags", 1, 4)
    assert call("GetMaxMoveForSelection", 2, M("EMBER")) == M("MAX_FLARE")
    w("gBattleTypeFlags", 1 | (1 << 22), 4)  # BATTLE_TYPE_INGAME_PARTNER
    assert call("GetMaxMoveForSelection", 2, M("EMBER")) == M("G_MAX_WILDFIRE")
    passed("G-Max checks the owner of the second battler in a partner battle")


if __name__ == "__main__":
    # Kleen | Exercise both Start lists with the old hide-Debug bit set
    # and clear. Derive action IDs from this build's menu declaration.
    has_debug = "Debug_ShowFromStart" in sym
    actions = Path("src/start_menu.c").read_text().split("// Menu actions", 1)[1].split("};", 1)[0]
    action_names = re.findall(r"^    MENU_ACTION_(\w+),", actions, re.M)
    for builder in ("BuildNormalStartMenu", "BuildRogueRunStartMenu"):
        for legacy_bits in (0, 4, 0x80000007):
            init()
            prefs = r("gSaveBlockPlayerPtr", 4) + 3276
            w(prefs, legacy_bits, 4)
            call(builder)
            rows = U.mem_read(sym["sCurrentStartMenuActions"], r("sNumStartMenuActions"))
            assert rows.count(action_names.index("DEBUG")) == int(has_debug)
            assert r(prefs, 4) == legacy_bits
    passed("Hub and run Start menus follow the build and ignore the old Debug switch")

    # Kleen | Keep a real party in the contest fixture so an empty slot
    # cannot mask a missing contest check.
    for builder in ("BuildNormalStartMenu", "BuildRogueRunStartMenu"):
        for state in ("locked", "empty", "ready", "contest"):
            init()
            call("FlagSet", 0x861)  # FLAG_SYS_POKEDEX_GET
            call("FlagSet", 0x862)  # FLAG_SYS_QUEST_LOG_GET
            if state != "locked":
                call("FlagSet", 0x860)  # FLAG_SYS_POKEMON_GET
            if state != "empty":
                call("CreateMon", sym["gPlayerParty"], S("EEVEE"), 20, 31, 1, 123, 1, 0)
                w("gPlayerPartyCount", 1)
            if builder == "BuildRogueRunStartMenu" or state == "contest":
                call("FlagSet", 0x20)  # FLAG_ROGUE_RUN_ACTIVE
            w("gRogueLocal", int(state == "contest"), 1, 25)  # catchingContest.isActive
            assert call("Rogue_IsCatchingContestActive") == (state == "contest")
            call(builder)
            count = r("sNumStartMenuActions")
            assert 0 < count <= 12
            rows = [action_names[i] for i in U.mem_read(sym["sCurrentStartMenuActions"], count)]
            assert rows.count("BAG") == (state != "contest"), (builder, state, rows)
            assert rows.count("QUICK_HEAL") == (state == "ready"), (builder, state, rows)
            if state == "ready":
                assert rows[:5] == ["POKEDEX", "POKEMON", "BAG", "QUICK_HEAL", "QUESTS"], rows
    passed("Quick Heal follows Bag in hub and run menus with an unlocked party outside contests")

    # Kleen | Each row owns a full spacing interval, including its icon.
    # Vertical movement wraps, while four-row jumps stop at either end.
    for count in range(1, 13):
        w("sNumStartMenuActions", count)
        spacing = call("StartMenuSpacing")
        top = call("StartMenuTop")
        bottom = 20 * 8 - top - count * spacing
        assert spacing >= 12 and min(top, bottom) >= 4 and abs(top - bottom) <= 1, (
            count, spacing, top, bottom)
        for position in range(count):
            for delta in (-1, 1, -4, 4):
                requested = position + delta
                expected = requested % count if abs(delta) == 1 else max(0, min(count - 1, requested))
                actual = call("StartMenuNextPosition", position, delta & 0xFFFFFFFF)
                assert actual == expected, (count, position, delta, actual, expected)
    passed("Start menu centers 1 to 12 rows, wraps vertically and clamps four-row jumps")

    # Exercise both ends of a full panel, with one guard tile on each side.
    # Use a regular action so the fixture needs neither a player name nor VRAM.
    init()
    tile_data = 0x2019000
    panel_size = 12 * 20 * 32
    guard = b"\xa5" * 32
    U.mem_write(tile_data - 32, guard + bytes(panel_size) + guard)
    # WindowTemplate (BG, left, top, width, height, palette, baseBlock), tileData
    U.mem_write(sym["gWindows"], struct.pack("<6BHI", 0, 18, 0, 12, 20, 14, 8, tile_data))
    w("sStartMenuWindowId", 0)
    w("sNumStartMenuActions", 12)
    U.mem_write(sym["sCurrentStartMenuActions"], bytes([action_names.index("BAG")]) * 12)

    def panel_pixels():
        assert U.mem_read(tile_data - 32, 32) == guard, "Start menu underrun"
        assert U.mem_read(tile_data + panel_size, 32) == guard, "Start menu overrun"
        return U.mem_read(tile_data, panel_size)

    call("StartMenuDrawPanel", 0)
    frame = panel_pixels()
    assert len(set(frame)) > 1, "Start menu frame missing"
    for row in (0, 11):
        w("sStartMenuCursorPos", 1)
        call("StartMenuDrawRow", row)
        plain = panel_pixels()
        assert plain != frame, ("Missing Start menu row", row)
        w("sStartMenuCursorPos", row)
        call("StartMenuDrawRow", row)
        assert panel_pixels() != plain, ("Missing selection", row)
        w("sStartMenuCursorPos", 1)
        call("StartMenuDrawRow", row)
        assert panel_pixels() == plain, ("Stale selection", row)
        frame = plain
    passed("Start menu frame and end rows stay in bounds and clear old highlights")

    # Kleen | Returning from the party refreshes the weather blend after
    # Start has already drawn. Keep its latest value to restore on close.
    init()
    w("sStartGlass", 1)
    w("sGpuRegBuffer", 0x3F41, 2, 0x50)  # BG0 blended against the field
    w("sGpuRegBuffer", 0x0C08, 2, 0x52)  # weather blend distinct from editable alpha
    call("StartMenuResumeGlass")
    # The user can set the panel opacity in Studio.
    a,b = map(int, re.search(r"#define\s+START_ALPHA\s+BLDALPHA_BLEND\(\s*(\d+)\s*,\s*(\d+)\s*\)", Path("src/start_menu.c").read_text()).groups())
    assert r("sGpuRegBuffer", 2, 0x52) == a + (b << 8)
    call("StartMenuResumeGlass")
    assert r("sFieldAlpha", 2) == 0x0C08
    w("sGpuRegBuffer", 0x009E, 2, 0x50)  # lightning owns the blend unit
    w("sGpuRegBuffer", 0x0C08, 2, 0x52)
    call("StartMenuResumeGlass")
    assert r("sGpuRegBuffer", 2, 0x52) == 0x0C08
    assert r("sFieldAlpha", 2) == 0x0C08
    passed("Start menu restores transparency after a party fade and respects lightning")

    init()
    # Cross-check the computed stride with the ROM's own name accessor.
    # The names occupy the same position in two consecutive species rows.
    first_name = call("RoguePokedex_GetSpeciesName", 1)
    second_name = call("RoguePokedex_GetSpeciesName", 2)
    assert second_name - first_name == species_stride, (second_name - first_name, species_stride)
    for i, slots in data.items():
        a = call("GetSpeciesInnate", i)
        assert a and a not in slots, (i, a, slots)
    passed("verified innate table for species count", len(data))  # INNATE_ASSIGNMENTS DUAL_ABILITY_LOGIC
    # These IDs are deliberately fixed for save compatibility. ID 303 is
    # Venusaurite. Test each item through the compiled bag and shop functions.
    call("InitHeap", 0x2019000, 0x10000)
    call("UpdateBagItemsPointers")
    # The 11 unfinished stones retain their IDs and inventory behaviour so
    # a save from a preview build can be opened in a standard build. Test the
    # expected public pool independently of the C filtering implementation.
    deferred = {1051, 1054, 1055, 1056, 1060, 1062, 1063, 1067, 1068, 1070, 1071}
    config = Path("include/config/za_megas.h").read_text()
    preview = int(re.search(r"^#define KLEEN_PREVIEW_MEGAS ([01])$", config, re.M)[1])
    for item in range(1028, 1073):
        enabled = call("Rogue_IsItemEnabled", item)
        assert enabled == (preview or item not in deferred), (item, enabled, preview)
        assert call("ItemId_GetPocket", item) == call("ItemId_GetPocket", 303), item
        assert call("ItemId_GetPrice", item) == call("ItemId_GetPrice", 303), item
        assert call("AddBagItem", item, 1) and call("GetItemCountInBag", item) == 1, item
        assert call("RemoveBagItem", item, 1) and call("GetItemCountInBag", item) == 0, item
    passed("All 45 new stone pocket, price and inventory checks")
    init()
    for i in [646, 1104, 1105]:
        for shiny in [0, 1]:
            assert call("MonSpeciesToFollowSpecies", i, shiny) == i + shiny * 10000
    passed("kyurem sprite roundtrip IDs")
    for i in [0, 1]:
        init()
        w("gCurrentTurnActionNumber", 2)
        mon(i, "KYUREM_BLACK", "TERAVOLT")
        assert call("BattlerHasTrait", i, A("TERAVOLT")) and call(
            "BattlerHasTrait", i, A("VOLT_ABSORB")
        )
        mon(i, "KYUREM_BLACK", "VOLT_ABSORB")
        assert not call("GetBattlerInnate", i)
    init()
    mon(1, "KYUREM_BLACK", "TERAVOLT")
    assert call("AbilityBattleEffects", 3, 1, 0, 254, 13) != 0
    assert call("AbilityBattleEffects", 3, 1, 0, 254, 10) == 0
    mon(0, "KYUREM_WHITE", "TURBOBLAZE")
    assert call("GetBattlerInnate", 1) == 0
    assert not call("AbilityBattleEffects", 3, 1, 0, 254, 13)
    passed("absorb, bypass, duplicate tests")
    init()
    mon(1, "ZORUA_HISUIAN", "ILLUSION")
    print("damage", damage("TACKLE"))
    init()

    # isolate stat multipliers and contact power modifiers
    def sample(a, b, c="NONE", d="NONE"):
        mon(0, "CHARMANDER", a)
        mon(1, "SQUIRTLE", c)
        innate("CHARMANDER", b)
        innate("SQUIRTLE", d)
        return damage("TACKLE"), call(
            "CalculateMoveDamage", M("TACKLE"), 0, 1, 0, 0, 0, 0, 0
        )

    samples = [
        sample(*x)
        for x in [
            ("NONE", "NONE"),
            ("TECHNICIAN", "NONE"),
            ("NONE", "TOUGH_CLAWS"),
            ("TECHNICIAN", "TOUGH_CLAWS"),
            ("TECHNICIAN", "TECHNICIAN"),
            ("NONE", "NONE", "NONE", "FUR_COAT"),
            ("NONE", "NONE", "MULTISCALE", "FUR_COAT"),
        ]
    ]
    print("power and defence AI/live", samples)
    assert all(u == v for u, v in samples)
    assert (
        samples[3] > max(samples[1:3])
        and samples[1] == samples[4]
        and samples[6] < samples[5] < samples[0]
    )
    passed("AI and live damage agree on stacked attack and defense modifiers")
    init()
    mon(0, "GLACEON", "SNOW_CLOAK")
    w("gBattleWeather", 1 << 12, 2)
    assert call("GetBattlerTotalSpeedStatArgs", 0, A("SNOW_CLOAK"), 0) == 200
    print("snow speed", call("GetBattlerTotalSpeedStatArgs", 0, A("SNOW_CLOAK"), 0))
    innate("GLACEON", "PRANKSTER")
    print("priority", call("GetMovePriority", 0, M("GROWL")))
    assert call("GetMovePriority", 0, M("GROWL")) == 1
    passed("Snow Cloak speed and Prankster priority")
    init()
    innate("SQUIRTLE", "WATER_VEIL")
    assert call("CanBeBurned", 1) == 0
    innate("SQUIRTLE", "LIMBER")
    assert call("CanBeParalyzed", 1) == 0 and call("CanBeBurned", 1) == 1
    passed("status immunities")
    init()
    mon(0, "TYRANITAR", "SAND_STREAM")
    print(
        "entry1",
        call("AbilityBattleEffects", 0, 0, 0, 0, 0),
        abilities.get(r("gLastUsedAbility", 2)),
        r("gBattleWeather", 2),
    )
    print(
        "entry2",
        call("AbilityBattleEffects", 0, 0, 0, 0, 0),
        abilities.get(r("gLastUsedAbility", 2)),
    )
    print(
        "entry3",
        call("AbilityBattleEffects", 0, 0, 0, 0, 0),
        abilities.get(r("gLastUsedAbility", 2)),
    )
    init()
    p = sym["gPlayerParty"]
    for species in ("CHARMANDER", "CHARMELEON", "CHARIZARD", "CHARIZARD_MEGA_X",
                    "CHARIZARD_MEGA_Y", "CHARIZARD_GIGANTAMAX"):
        assert call("GetSpeciesInnate", S(species)) == A("TURBOBLAZE"), species
    w(p + 12, S("CHARMANDER"), 2)
    print("summary", call("GetMonData2", p, 78), call("GetMonData2", p, 79))
    assert call("GetMonData2", p, 79) == 0
    assert call("GetMonData2", p, 82) == A("TURBOBLAZE")
    assert call("UnlockMonInnate", p, A("TURBOBLAZE")) == 1
    assert call("UnlockMonInnate", p, A("TURBOBLAZE")) == 0
    assert call("GetMonData2", p, 79) == A("TURBOBLAZE")
    w(p + 20, (r(p + 20, 4) & ~511) | A("BEAST_BOOST"), 4)
    assert call("GetMonData2", p, 78) == A("BEAST_BOOST") and call(
        "GetMonData2", p, 79
    ) == A("TURBOBLAZE")
    w(p + 20, (r(p + 20, 4) & ~511) | A("TURBOBLAZE"), 4)
    assert call("GetMonData2", p, 79) == 0
    passed("custom primary and duplicate summary")

# Kleen | The size byte follows the last four-byte GBA pointer in each
# stack. Read the capacity from the same header as the battle engine.
stack_depth = int(re.search(
    r"^#define BATTLE_SCRIPT_STACK_DEPTH\s+(\d+)",
    Path("include/battle.h").read_text(), re.M,
).group(1))
init()
resources = r("gBattleResources", 4)
script_stack = r(resources, 4, 4)
ss = script_stack + 4 * stack_depth
cb = r(resources, 4, 8) + 4 * stack_depth


def setup(a, b, i=0):
    init()
    mon(i, "SQUIRTLE", a)
    innate("SQUIRTLE", b)


def event(kind, i=0):
    return call("AbilityBattleEffects", kind, i, 0, 0, 0)


for a, b in [
    ("DRIZZLE", "DROUGHT"),
    ("SAND_STREAM", "SNOW_WARNING"),
    ("GRASSY_SURGE", "ELECTRIC_SURGE"),
    ("ORICHALCUM_PULSE", "DRIZZLE"),
    ("DROUGHT", "SAND_STREAM"),
    ("DRIZZLE", "DRIZZLE"),
]:
    for x, y in [(a, b), (b, a)]:
        setup(x, y)
        results = []
        for j in range(10):
            e = event(0)
            if e:
                results.append(
                    (
                        e,
                        abilities[r("gLastUsedAbility", 2)],
                        r("gBattleWeather", 2),
                        r("gFieldStatuses", 4),
                        r(ss),
                        r(cb),
                    )
                )
        print(x, y, results)
        assert (
            len(results) == 1
            and results[0][1]
            == next(
                t
                for t in (
                    "ORICHALCUM_PULSE",
                    "DRIZZLE",
                    "DROUGHT",
                    "SNOW_WARNING",
                    "SAND_STREAM",
                    "ELECTRIC_SURGE",
                    "GRASSY_SURGE",
                )
                if t in (a, b)
            )
            and results[0][-2:] == (1, 1)
        )
passed("Single weather or terrain on conflicting entry abilities in either order")  # ENTRY_TRAITS


def script():
    high = 0
    for j in range(100):
        pc = r("gBattlescriptCurrInstr", 4)
        high = max(high, r(ss))
        if pc == 0:
            return high
        op = r(pc)
        w("gBattleControllerExecFlags", 0, 4)
        if pc == sym["BattleScript_AbilityPopUp"]:
            # Kleen | Both the animation and battle interpreters have a local
            # Cmd_return. Symbol order varies across hosts. Skip the visual
            # popup using the battle interpreter's own stack operation.
            depth = r(ss)
            assert 0 < depth <= stack_depth, ("ability popup depth", depth)
            resume = r(script_stack, 4, 4 * (depth - 1))
            call("BattleScriptPop")
            assert (r(ss), r("gBattlescriptCurrInstr", 4)) == (depth - 1, resume), (
                "ability popup did not return to its caller", hex(resume)
            )
        elif op in [0x12, 0x39, 0x45]:
            w("gBattlescriptCurrInstr", pc + (7 if op == 0x45 else 3), 4)
        else:
            sym["op"] = r("gBattleScriptingCommandsTable", 4, 4 * op)
            call("op")
    raise ValueError("timeout", hex(pc), hex(op))


def stat(i):
    return r("gBattleMons", 1, 96 + 24 + i)


for x, y in [
    ("DEFIANT", "WEAK_ARMOR"),
    ("WEAK_ARMOR", "DEFIANT"),
    ("DEFIANT", "COMPETITIVE"),
    ("COMPETITIVE", "DEFIANT"),
]:
    setup(x, y, 1)
    if "WEAK_ARMOR" in [x, y]:
        w("gSpecialStatuses", 1, 4, 24 + 4)
        e = event(5, 1) if x == "WEAK_ARMOR" else call("RunInnateEffect", 5, 1)
        assert e and r(ss) == 1
        peak = script()
        print(x, y, "self", stat(1), stat(2), stat(3), r(ss), peak)
        assert (stat(1), stat(2), stat(3), r(ss)) == (6, 5, 8, 0)
    call("ChangeStatBuffs", 0xFFFFFF88, 2, 1, 0)
    for j in range(100):
        call("PrepareStringBattle", 216, 1)
    assert r(ss) == 1
    peak = script()
    print(x, y, "foe", stat(1), stat(4), r(ss), peak)
    assert (
        stat(1) == 8 and stat(4) == (6 if "WEAK_ARMOR" in (x, y) else 8) and r(ss) == 0
    )
passed("Defiant, Competitive and Weak Armor on self and opponent stat changes")  # DROP_REACTIONS
# A reaction needs three script slots and one callback. The old limit
# should now be safe, as should the exact boundary of that reservation.
for m, n in [(6, 0), (8, 8), (stack_depth - 3, stack_depth - 1)]:
    setup("BLAZE", "DRIZZLE")
    w(ss, m)
    w(cb, n)
    assert event(0) == 1 and r("gBattleWeather", 2)
    assert (r(ss), r(cb)) == (m + 1, n + 1)
for m, n in [(stack_depth - 2, 0), (stack_depth - 1, stack_depth - 1),
             (stack_depth, 0), (0, stack_depth)]:
    setup("BLAZE", "DRIZZLE")
    w(ss, m)
    w(cb, n)
    assert event(0) == 0 and not r("gBattleWeather", 2) and r(ss) == m and r(cb) == n
    setup("BLAZE", "DEFIANT", 1)
    w(ss, m)
    w(cb, n)
    call("PrepareStringBattle", 216, 1)
    assert r(ss) == m and r(cb) == n
passed("near capacity guards")  # ENTRY_TRAITS
setup("BLAZE", "OPPORTUNIST")
mon(1, "CHARMANDER", "OPPORTUNIST")
call("ChangeStatBuffs", 8, 1, 1, 0)
assert event(18) == 1
w("gBattlerTarget", 0)
# The script marks only the copied change. A later real gain can be copied.
copied_shift = int(re.search(r"#define STAT_CHANGE_COPIED\s+\(1 << (\d+)\)",
                             Path("include/constants/battle_script_commands.h").read_text()).group(1))
call("ChangeStatBuffs", 8, 1, 1 | (1 << copied_shift), 0)
assert event(18) == 0
call("ChangeStatBuffs", 8, 1, 1, 0)
assert event(18) == 1
passed("Opportunist no rebound")  # OPPORTUNIST_COPY

# Kleen | Execute the real queue reader and stat change from each linked
# script. Manually forcing STAT_CHANGE_COPIED would hide a missing flag.
mirror_herb = int(re.search(r"^#define ITEM_MIRROR_HERB\s+(\d+)",
                            Path("include/constants/items.h").read_text(), re.M)[1])
for herb_first in (True, False):
    init()
    herb, ability = (0, 1) if herb_first else (1, 0)
    w("gBattleMons", mirror_herb, 2, 96 * herb + 48)
    w("gBattleMons", A("OPPORTUNIST"), 2, 96 * ability + 32)
    w("gBattleMons", 0, 2, 96 + 70)
    # Leave an unprocessed +1 Defense entry grant on the observer. An
    # attack copy must neither merge with it nor pick up the totem flag.
    totem = bytes([0x82, 0, 1, 0, 0, 0, 0, 0])
    U.mem_write(sym["gQueuedStatBoosts"], totem)
    call("ChangeStatBuffs", 8, 1, 1, 0)  # Battler 1 gains one Attack stage.
    assert U.mem_read(sym["gQueuedStatBoosts"], len(totem)) == totem
    assert event(18) == 1 and r("gBattlerAttacker") == 0
    if herb_first:
        w("gBattleMons", 0, 2, 48)  # The Herb script consumes it before applying boosts.
    pc = sym["BattleScript_HerbBoosts" if herb_first else "BattleScript_OpportunistBoosts"]
    w("gBattlescriptCurrInstr", pc, 4)
    for opcode in (0x76, 0x89):  # various, statbuffchange
        pc = r("gBattlescriptCurrInstr", 4)
        assert r(pc) == opcode, (hex(pc), opcode)
        sym["op"] = r("gBattleScriptingCommandsTable", 4, 4 * opcode)
        call("op")
    assert r("gBattleMons", 1, 25) == stat(1) == 7
    assert event(18) == 0, "A copy must never activate the opposing copier"
    assert U.mem_read(sym["gQueuedStatBoosts"], len(totem)) == totem
    # A new, genuine Speed gain by battler 0 must still reach battler 1.
    call("ChangeStatBuffs", 8, 3, 1, 0)
    assert event(18) == 1 and r("gBattlerAttacker") == 1
    assert r("gBattlescriptCurrInstr", 4) == sym[
        "BattleScript_OpportunistCopyStatChange" if herb_first else "BattleScript_MirrorHerbCopyStatChangeEnd3"
    ]
passed("Mirror Herb and Opportunist ignore one another but copy later real boosts")  # OPPORTUNIST_COPY


init()
call("InitHeap", 0x2019000, 0x10000)
complete = S("KYUREM_COMPLETE")
assert call("GetFormSpeciesId", S("KYUREM"), 3) == complete
assert call("GetFormSpeciesId", complete, 0) == S("KYUREM")
assert call("SpeciesToGen", complete) == 5
assert call("RoguePokedex_GetSpeciesBST", complete) == 780
assert call("RoguePokedex_IsSpeciesLegendary", complete)
assert call("Rogue_GetEggSpecies", complete) == complete
assert call("Rogue_GetLegendaryRoomForSpecies", complete) != 0
assert call("GetSpeciesInnate", complete) == A("THERMAL_MASTERY")
assert call("RoguePokedex_IsSpeciesValidBoxLegendary", complete)
assert call("Rogue_GetSpeciesEvolutionChainTypeFlags", complete) == call(
    "Rogue_GetSpeciesEvolutionChainTypeFlags", S("KYUREM")
)
assert call("GetMonIconPtr", complete, 0, 255) == sym["gMonIcon_KyuremComplete"]
ow = sym["gFollowMonGraphicsInfo"] + 12 * complete
assert struct.unpack("<III", U.mem_read(ow, 12)) == (
    sym["gObjectEventGraphicsInfo_Mon_kyurem_complete"],
    sym["gObjectEventPal_Overworld_kyurem_complete"],
    sym["gObjectEventPal_Overworld_kyurem_complete_shiny"],
)
eternal = S("FLOETTE_ETERNAL_FLOWER")
assert call("SpeciesToGen", eternal) == 9
assert call("RoguePokedex_IsSpeciesLegendary", eternal)
assert call("RoguePokedex_IsSpeciesValidBoxLegendary", eternal)
assert not call("RoguePokedex_IsSpeciesLegendary", S("FLOETTE"))
assert call("Rogue_GetLegendaryRoomForSpecies", eternal) != 0
for dex in range(37):
    call("RoguePokedex_SetDexVariant", dex)
    enabled = lambda sp: call("Query_IsSpeciesEnabledForceDexChecking", S(sp))
    assert enabled("KYUREM_COMPLETE") == enabled("KYUREM"), dex
    assert bool(enabled("FLOETTE_ETERNAL_FLOWER")) == (dex in (34, 35)), dex
passed("Complete form, stats, room and 37 dex variants")  # NATIONAL_DEX_LISTS COMPLETE_KYUREM
for dex, size in ((34, 232), (35, 364), (36, 222)):
    call("RoguePokedex_SetDexVariant", dex)
    assert call("RoguePokedex_GetDexRegion") == 10
    assert call("RoguePokedex_GetCurrentDexLimit") == size
    assert call("RoguePokedex_GetDexGenLimit") == (3 if dex == 36 else 9)
    pool = {call("SelectLegendarySpecies", 2) for _ in range(128)}
    assert (eternal in pool) == (dex != 36), (dex, pool)
    assert 0 not in pool
    if dex == 34:
        assert call("SelectLegendarySpecies", 0) == S("DIANCIE")
        assert call("SelectLegendarySpecies", 1) == S("DIANCIE")
passed("Eternal Flower, both Z-A dexes and Colosseum + XD")
for dex in (11, 10):
    call("RoguePokedex_SetDexVariant", dex)
    print(
        "dex",
        call("RoguePokedex_GetDexVariant"),
        [call("Query_IsSpeciesEnabledForceDexChecking", i) for i in [646, 1104, 1105]],
    )
    pool = set()
    for j in range(192):
        pool.add(call("SelectLegendarySpecies", 2))
    print(pool)
    assert complete in pool
    assert (pool & {646, 1104, 1105}) == ({1104, 1105} if dex == 11 else {646})
passed("Kyurem encounter pools for both regional Dex variants")  # NATIONAL_DEX_LISTS COMPLETE_KYUREM
# Two opposing Opportunists in a double battle should each get one script.  # OPPORTUNIST_COPY
init()
w("gBattlersCount", 4)
w("gBattleTypeFlags", 1, 4)
mon(2, "BULBASAUR", "OPPORTUNIST")
mon(3, "MEW", "OPPORTUNIST")
innate("CHARMANDER", "OPPORTUNIST")
innate("SQUIRTLE", "OPPORTUNIST")
call("ChangeStatBuffs", 8, 1, 1, 0)
assert [event(18) for _ in range(4)] == [1, 1, 0, 0]
assert r(ss) == 2 and r(cb) == 2
passed("Doubles Opportunist queue exhausted")  # OPPORTUNIST_COPY

# Entry conflicts across different groups may run both. Repeated polls must settle.
for first, second in [("DRIZZLE", "ELECTRIC_SURGE"), ("ELECTRIC_SURGE", "DRIZZLE")]:
    setup(first, second)
    assert [event(0) for _ in range(12)] == [1, 1] + [0] * 10
    assert r("gBattleWeather", 2) == 1 and r("gFieldStatuses", 4) & 256
    assert (r(ss), r(cb)) == (2, 2)
passed("Weather and terrain together")  # ENTRY_TRAITS

# A full stat cannot trigger another successful boost. Trace must resolve before dispatch.
setup("DEFIANT", "COMPETITIVE", 1)
w("gBattleMons", 12, 1, 96 + 25)
w("gBattleMons", 12, 1, 96 + 28)
call("PrepareStringBattle", 216, 1)
assert r(ss) == 0
innate("SQUIRTLE", "TRACE")
assert call("GetBattlerInnate", 1) == A("ILLUMINATE")
passed("Stat caps and Trace fallback")  # INNATE_SUBSTITUTIONS


# Individual unlocks and menu callbacks. Run on this fork's release ROM.
def test_innate_patch():  # PERMANENT_INNATE
    pc = 0x2021000
    p = sym["gPlayerParty"]
    e = sym["gEnemyParty"]

    def get(k, a=p):
        return call("GetMonData2", a, k)

    def setv(k, v, a=p):
        w(pc + 200, v, 4)
        call("SetMonData", a, k, pc + 200)

    def state(a=p):
        return tuple(get(k, a) for k in (78, 79, 82, 83))

    # Dynamic OT carries three permanent moves. Only the second word  # SAFARI_RECONSTRUCTION
    # distinguishes an ability override from a locked innate override.  # DUAL_ABILITY_LOGIC
    old = 0xC0000000 | 57 | (85 << 10) | (33 << 20)
    new = old + 1
    overrides = {old: A("TECHNICIAN"), new: (A("TECHNICIAN") << 9) | (1 << 26)}

    def make(sp="VOLCARONA", ot=0, a=p):
        U.mem_write(a, bytes(72))
        setv(8, S(sp), a)
        setv(1, ot, a)
        w(a + 20, overrides.get(ot, 0), 4)
        U.mem_write(a + 50, b"\xbb\xbc\xbd\xff")

    def unlock(a=p):
        return call("UnlockMonInnate", a, get(82, a))

    init()
    call("InitHeap", 0x2019000, 0x10000)
    call("CreateMon", p, complete, 84, 31, 1, 123, 1, 0)
    assert get(8) == complete and get(78) == A("TRINITY_CORE")
    assert [get(k) for k in range(10, 14)] == [
        M("ICE_BURN"), M("FREEZE_SHOCK"), M("BLUE_FLARE"), M("BOLT_STRIKE")
    ]
    assert get(79) == 0 and get(82) == A("THERMAL_MASTERY")
    assert unlock()
    assert get(79) == A("THERMAL_MASTERY")
    setv(40, 1)  # MON_DATA_IS_SHINY
    call("RogueSafari_CopyToSafariMon", p, pc)
    make(a=e)
    call("RogueSafari_CopyFromSafariMon", pc, e)
    assert get(8, e) == complete and get(40, e) == 1 and state(e) == state(p)
    call("GetSetPokedexSpeciesFlag", complete, 5)  # FLAG_SET_CAUGHT_SHINY
    assert all(call("GetSetPokedexSpeciesFlag", complete, k) for k in range(3))
    assert not call("GetSetPokedexSpeciesFlag", S("PIKIN_MEGA"), 0)
    passed("Kyurem-C level 84 moves, innate, shiny Safari round trip and dex flags")  # DUAL_ABILITY_LOGIC

    # Inject unsafe IDs at each boundary, including the 9-bit trait of
    # an already unlocked save and the two bytes of a live battle slot.
    replacements = {
        A("TRACE"): A("ILLUMINATE"),
        A("MULTITYPE"): A("RECKLESS"),
        A("ILLUSION"): A("ANALYTIC"),
        A("IMPOSTER"): A("INFILTRATOR"),
        A("COMATOSE"): A("CORROSION"),
        A("RECEIVER"): A("TANGLING_HAIR"),
        A("POWER_OF_ALCHEMY"): A("BEAST_BOOST"),
        A("WANDERING_SPIRIT"): A("PERISH_BODY"),
        A("NEUTRALIZING_GAS"): A("PASTEL_VEIL"),
    }
    init()
    sp = S("VOLCARONA")
    for raw in [*range(ids["ABILITIES_COUNT"] + 1), 65535]:
        w("sSpeciesInnates", raw, 2, 2 * sp)
        expected = replacements.get(raw, raw if raw < ids["ABILITIES_COUNT"] else 0)
        assert call("GetSpeciesInnate", sp) == expected
    for raw, safe in replacements.items():
        assert abs(raw - safe) == 1 and safe not in replacements
        w("sSpeciesInnates", raw, 2, 2 * sp)
        make()
        assert state()[1:] == (0, safe, 0)
        assert not call("UnlockMonInnate", p, raw)
        assert unlock() and state()[1:] == (safe, safe, 1)
        for k in range(4):
            setv(10 + k, 100 + k)
        w(p + 20, raw << 9, 4)
        assert state()[1:] == (safe, safe, 1)
        assert [get(10 + k) for k in range(4)] == list(range(100, 104))
        call("CopyMonAbilityAndTypesToBattleMon", 0)
        assert call("GetBattlerInnate", 0) == safe
        w("gBattleMons", raw, 2, 70)
        assert call("GetBattlerInnate", 0) == safe
        assert not call("IsNeutralizingGasOnField")
        setv(75, raw)
        assert get(78) == raw
    passed(
        "All 9 forbidden innates redirected, remaining IDs, locks and primary abilities preserved"
    )

    init()
    make()
    print("locked", state())
    assert state()[1:] == (0, 312, 0)
    for k in range(10, 14):
        setv(k, 950 + k)
    call("CopyMonAbilityAndTypesToBattleMon", 0)
    assert call("GetBattlerInnate", 0) == 0
    assert not call("UnlockMonInnate", p, 1) and unlock() and not unlock()
    assert state()[1:] == (312, 312, 1)
    for k in range(10, 14):
        assert get(k) == 950 + k
        setv(k, k + 1)
        assert get(k) == k + 1 and get(79) == 312
    call("CopyMonAbilityAndTypesToBattleMon", 0)
    assert call("GetBattlerInnate", 0) == 312
    U.mem_write(e, bytes(U.mem_read(p, 60)))
    assert state(e) == state()
    call("CopyMonAbilityAndTypesToBattleMon", 1)
    assert call("GetBattlerInnate", 1) == 312
    make(a=e)
    call("CopyMonAbilityAndTypesToBattleMon", 1)
    assert call("GetBattlerInnate", 1) == 0
    setv(8, S("LARVESTA"))
    assert get(79) == call("GetSpeciesInnate", S("LARVESTA"))
    setv(8, S("VOLCARONA"))
    assert get(79) == 312
    passed("move ID, species changes, boxed copy, battle both sides and switching")
    for flag in (0, 1):
        make()
        if flag:
            assert unlock()
        call("RogueSafari_CopyToSafariMon", p, pc)
        assert r(pc + 6) & 128 == flag * 128
        make(a=e)
        call("RogueSafari_CopyFromSafariMon", pc, e)
        assert state() == state(e)
    passed("Safari")

    # Kleen | The global switch hides live slot two, including previously
    # copied battle slots. It must not write back to the boxed records.
    init()
    no_innates = 1 << 7
    settings = r("gSaveBlockPlayerPtr", 4) + 3272
    for ot in (0, old, new):
        make("SALAMENCE", ot)
        make(a=e)
        assert unlock()
        original, locked = state(), state(e)
        records = [bytes(U.mem_read(a, 72)) for a in (p, e)]
        call("CopyMonAbilityAndTypesToBattleMon", 0)
        assert call("GetBattlerInnate", 0) == original[1] != 0
        w(settings, no_innates, 4)
        assert not call("GetBattlerInnate", 0)
        assert state() == (original[0], 0, original[2], 1)
        assert not call("GetBoxMonData", p, 79, 0)
        assert call("GetBoxMonData", p, 83, 0) == 1
        assert state(e) == locked and not call("GetInnateToUnlock", e) and not unlock(e)
        for slot in (0, 1):
            call("CopyMonAbilityAndTypesToBattleMon", slot)
            assert not call("GetBattlerInnate", slot)
        assert records == [bytes(U.mem_read(a, 72)) for a in (p, e)]
        call("RogueSafari_CopyToSafariMon", p, pc)
        call("RogueSafari_CopyFromSafariMon", pc, e)
        assert state(e) == state()
        w(settings, 0, 4)
        assert state(e) == state() == original
        call("CopyMonAbilityAndTypesToBattleMon", 1)
        assert call("GetBattlerInnate", 1) == original[1]
    passed("Turning Play with innate off preserves locked, active and Unique records through PC, battle and Safari")

    for idx in range(1, 64):
        pool_id = r("sDynamicCustomMonAbilities", 2, 2 * (idx - 1))
        for flag in (0, 1):
            make("SALAMENCE", old)
            w(p + 20, (pool_id << 9) | (1 << 26) if flag else pool_id, 4)
            assert call("RogueGift_GetCustomMonMoveCount", old) == 3
            assert call("RogueGift_GetCustomMonMove", old, 2) == 33
            if flag:
                assert get(82) == (replacements.get(pool_id, pool_id) or call("GetSpeciesInnate", S("SALAMENCE")))
            else:
                assert get(75) == pool_id
    make("SALAMENCE", old)
    print("old unique", state())
    assert get(78) == A("TECHNICIAN") and get(79) == 0
    make("SALAMENCE", new)
    print("new unique", state())
    assert get(78) != A("TECHNICIAN") and state()[1:] == (0, A("TECHNICIAN"), 0)
    assert unlock()
    setv(8, S("BAGON"))
    assert get(79) == A("TECHNICIAN")
    passed("unique 126 combinations, custom activation and evolution")
    print("patch price", call("ItemId_GetPrice", 37))
    # Exercise real serialization, move editing and both kinds of generated unique.
    init()
    for i in range(6):
        a = p + i * 72
        make(a=a)
        for k in range(10, 14):
            setv(k, k + i, a)
        if i % 2:
            assert unlock(a)
        for k in range(31, 37):
            setv(k, 31, a)
    w("gPlayerPartyCount", 6)
    orig = bytes(U.mem_read(p, 432))
    call("SavePlayerParty")
    U.mem_write(p, bytes(432))
    call("LoadPlayerParty")
    assert bytes(U.mem_read(p, 432)) == orig
    for i in range(6):
        a = p + i * 72
        assert get(79, a) == 312 * (i % 2)
        call("BoxMonToMon", a, e)
        assert state(e) == state(a)
        for k in range(10, 14):
            assert get(k, e) == k + i
    passed(
        "6 party slots mixed locked and activated preserved through SavePlayerParty, LoadPlayerParty, BoxMonToMon, move/IV edits"
    )
    init()
    # init resets EWRAM, including the allocator. Debug queries allocate
    # temporary tracking data while constructing each dynamic gift.
    call("InitHeap", sym["gHeap"], 0x10000)
    for rare in range(3):
        kinds = set()
        for i in range(90):
            uid = call("RogueGift_CreateDynamicMonId", rare, S("SALAMENCE"), pc)
            traits = r(pc, 4)
            assert (traits >> 27) & 3 == rare
            assert call("RogueGift_GetCustomMonMoveCount", uid) == [2, 1, 3][rare]
            extra = (traits >> 9) & 511
            primary = traits & 511
            assert bool(extra) == bool(traits & (1 << 26))
            kinds.add((bool(primary), bool(extra)))
            if extra:
                assert extra not in [primary, call("GetSpeciesInnate", S("SALAMENCE"))] + [
                    call("GetAbilityBySpecies", S("SALAMENCE"), i, 0) for i in range(3)
                ]
        assert kinds == [{(False, False)}, {(True, False), (False, True)},
                         {(True, False), (False, True), (True, True)}][rare]
    for flag, uid in enumerate((old, new)):
        call("RogueGift_CreateWithTraits", uid, overrides[uid], p, S("SALAMENCE"), 50, 31)
        print("generated unique", flag, state(), hex(get(1)))
        assert get(1) == uid and get(79) == get(83) == 0
        assert get(82 if flag else 78) == A("TECHNICIAN")
        assert unlock()
        assert get(79) == (
            A("TECHNICIAN") if flag else call("GetSpeciesInnate", S("SALAMENCE"))
        )

    # Skip graphics/audio, waiting and button polling. Bag operations and the
    # party task are the original ARM code. Reserve task 1 for the text printer.
    def hook(name, cb):
        def run(u, addr, size, _):
            v = cb()
            u.reg_write(UC_ARM_REG_R0, v & 0xFFFFFFFF if v else 0)
            u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))

        return U.hook_add(UC_HOOK_CODE, run, None, sym[name], sym[name])

    sym["PrintMessage"] = min(
        (
            int(l.split()[0], 16)
            for l in symbols
            if l.endswith(" PrintMessage")
        ),
        key=lambda a: abs(a - sym["Task_AbilityPatch"]),
    )
    # The compiler can inline DisplayPartyMenuMessage into the item task.
    patch_messages = []
    for name in ("PrintMessage", "DisplayPartyMenuMessage"):
        hook(name, lambda: patch_messages.append(U.reg_read(UC_ARM_REG_R0)))
    for (
        name
    ) in "CreateTask CreateYesNoMenu FuncIsActiveTask PlaySE ScheduleBgCopyTilemapToVram IsPartyMenuTextPrinterActive PartyMenuDisplayYesNoMenu ClearStdWindowAndFrameToTransparent ClearWindowTilemap DisplayPartyMenuStdMessage SetUpItemUseCallback".split():
        hook(name, lambda name=name: 1 if name == "CreateTask" else 0)
    choice = 0
    hook("Menu_ProcessInputNoWrapClearOnChoose", lambda: choice)

    def pack(item, count):
        w("gSpecialVar_ItemId", item, 2)
        call("UpdateBagItemsPointers")
        if count:
            assert call("AddBagItem", item, count)
        assert call("GetItemCountInBag", item) == count
        assert (
            call("ItemId_GetFieldFunc", item)
            == sym["ItemUseOutOfBattle_AbilityPatch"] + 1
        )
        call("ItemUseOutOfBattle_AbilityPatch", 0)
        assert r("gItemUseCB", 4) == sym["ItemUseCB_AbilityPatch"] + 1

    def usepatch(answer, slot=0, action="AbilityPatch"):
        nonlocal choice
        choice = answer
        patch_messages.clear()
        w("gPartyMenu", slot, 1, 9)
        w("gTasks", 0x8000001, 4)
        call("ItemUseCB_" + action, 0, 0x8000001)
        for i in range(10):
            if r("gTasks", 4) != sym["Task_" + action] + 1:
                break
            call("Task_" + action, 0)
        else:
            raise AssertionError("stalled")
        return r("gTasks", 4) - 1

    # Kleen | Exercise the actual bag callback, including No, B and a
    # confirmation after the last mushroom has already been removed.
    init()
    call("InitHeap", 0x2019000, 0x10000)
    call("UpdateBagItemsPointers")
    assert call("AddBagItem", 716, 1)
    assert call("AddBagItem", 143, 1)
    w("gSpecialVar_ItemId", 143, 2)
    assert call("ItemId_GetFieldFunc", 143) == sym["ItemUseOutOfBattle_MaxMushroom"] + 1
    call("ItemUseOutOfBattle_MaxMushroom", 0)
    assert r("gItemUseCB", 4) == sym["ItemUseCB_MaxMushroom"] + 1
    make("CHARMANDER")
    assert usepatch(0, action="MaxMushroom") == sym["Task_ClosePartyMenuAfterText"]
    make("CHARIZARD")
    for answer in (1, -1):
        assert usepatch(answer, action="MaxMushroom") == 0x8000000
        assert not get(67) and call("GetItemCountInBag", 143) == 1
    assert usepatch(0, action="MaxMushroom") == sym["Task_ClosePartyMenu"]
    assert get(67) and not call("GetItemCountInBag", 143)
    call("RogueSafari_CopyToSafariMon", p, pc)
    call("RogueSafari_CopyFromSafariMon", pc, e)
    assert get(67, e)
    make("CHARIZARD")
    assert usepatch(0, action="MaxMushroom") == sym["Task_ClosePartyMenuAfterText"]
    assert not get(67)
    assert call("AddBagItem", 143, 1)
    call("RogueQuest_SetMonMasteryFlag", S("CHARIZARD"))
    assert usepatch(0, action="MaxMushroom") == sym["Task_ClosePartyMenuAfterText"]
    assert not get(67) and call("GetItemCountInBag", 143) == 1
    passed("Max Mushrooms handle cancellation, eligibility, consumption, mastery and Safari")

    init()
    make()
    pack(37, 1)
    w(settings, no_innates, 4)
    assert usepatch(0) == sym["Task_ClosePartyMenuAfterText"]
    assert not get(83) and call("GetItemCountInBag", 37) == 1
    assert patch_messages == [sym["sText_InnatePatchDisabled"]]
    call("SetDefaultFontsPointer")
    assert call("GetStringWidth", 1, patch_messages[0], 0) <= 224
    w(settings, 0, 4)
    w("sSpeciesInnates", A("TRACE"), 2, 2 * sp)
    assert usepatch(0) == sym["Task_ClosePartyMenu"]
    assert state()[1:] == (A("ILLUMINATE"), A("ILLUMINATE"), 1)
    assert call("GetItemCountInBag", 37) == 0
    call("CopyMonAbilityAndTypesToBattleMon", 0)
    for _ in range(3):
        assert not call("AbilityBattleEffects", 0, 0, 0, 0, 0)
    passed("Innate Patch with Trace selected consumes one item and never launches Trace")  # PERMANENT_INNATE DUAL_ABILITY_LOGIC
    init()
    make()
    pack(37, 2)
    setv(75, A("MEGA_SOL"))
    assert (
        usepatch(0) == sym["Task_ClosePartyMenuAfterText"]
        and not get(83)
        and call("GetItemCountInBag", 37) == 2
    )
    make()
    for answer in (1, -1):
        assert (
            usepatch(answer) == 0x8000000
            and get(79) == 0
            and call("GetItemCountInBag", 37) == 2
        )
        assert not r("gPartyMenuUseExitCallback")
    assert (
        usepatch(0) == sym["Task_ClosePartyMenu"]
        and get(79) == 312
        and call("GetItemCountInBag", 37) == 1
    )
    assert (
        usepatch(0) == sym["Task_ClosePartyMenuAfterText"]
        and call("GetItemCountInBag", 37) == 1
    )
    make(a=p + 72)
    setv(37, 1, p + 72)
    assert (
        usepatch(0, 1) == sym["Task_ClosePartyMenuAfterText"]
        and get(79, p + 72) == 0
        and call("GetItemCountInBag", 37) == 1
    )
    make("SALAMENCE", new, p + 72)
    assert (
        usepatch(0, 1) == sym["Task_ClosePartyMenu"]
        and get(79, p + 72) == A("TECHNICIAN")
        and call("GetItemCountInBag", 37) == 0
    )
    assert get(79) == 312
    make()
    assert usepatch(0) == sym["Task_ClosePartyMenuAfterText"] and not get(79)
    init()
    make("CHARMANDER")
    pack(91, 1)
    assert (
        usepatch(0) == sym["Task_ClosePartyMenu"]
        and get(38) == 2
        and not get(79)
        and call("GetItemCountInBag", 91) == 0
    )
    passed(
        "real bag and party task, no/B/yes, second slot unique, already active, egg, empty bag, normal Ability Patch"
    )
    init()
    # Supply only the run context. Trainer classes are read from the compiled table.
    badges = 0
    hook("Rogue_IsRunActive", lambda: running)
    hook("Rogue_GetCurrentDifficulty", lambda: badges)
    running = 1
    U.ctl_flush_tb()

    # Debug builds add trainers. Search the whole linked table, including
    # the final classes, without reading into the following ROM object.
    table_size = next(int(l.split()[1], 16) for l in symbols if l.endswith(" gRogueTrainers"))
    assert table_size % 56 == 0

    def trindex(flag):
        return next(
            i for i in range(table_size // 56) if r("gRogueTrainers", 4, i * 56 + 12) & 63 == flag
        )

    def ace(flag, n, dyn=6, tera=6, seed=1):
        nonlocal badges
        badges = n
        for i in range(3):
            make(a=e + i * 72)
        w("sTrainerTemp", dyn)
        w("sTrainerTemp", tera, 1, 1)
        w("gRogueRun", seed, 2, 0x454)
        call("TryUnlockTrainerAce", trindex(flag), e, 3)
        return [i for i in range(3) if get(79, e + i * 72)]

    assert (
        ace(1, 0) == [2]
        and ace(1, 7, 0) == [0]
        and ace(1, 8) == []
        and ace(1, 12, 2, 1) == [1]
    )
    assert ace(2, 3) == [] and ace(2, 4) == [2]
    w(settings, no_innates, 4)
    assert not ace(2, 4) and not any(get(83, e + i * 72) for i in range(3))
    assert not call("Rogue_IsItemEnabled", 37) and call("Rogue_IsItemEnabled", 91)
    w(settings, 0, 4)
    assert not ace(8, 10) and not ace(16, 6) and not ace(32, 8)
    running = 0
    assert not ace(1, 5)
    running = 1
    U.ctl_flush_tb()
    wins = [s for s in range(512) if ace(4, 5, seed=s)]
    assert 3 <= len(wins) <= 34 and ace(4, 5, seed=wins[0]) == [2]
    passed("trainer ace cases OK, route wins in 512 seeds:", len(wins))

    # Kleen | A qualifying route seed, boss, champion and rival all stay
    # locked. A hub Patch remains in the bag, even after repeated attempts.
    init()
    make()
    running = 0
    pack(37, 1)
    w(settings, no_innates, 4)
    running = 1
    for flag, n, seed in ((1, 0, 1), (1, 12, 1), (2, 4, 1), (4, 5, wins[0])):
        assert not ace(flag, n, seed=seed)
        assert not any(get(83, e + i * 72) for i in range(3))
    original = bytes(U.mem_read(p, 72))
    for _ in range(2):
        assert usepatch(0) == sym["Task_ClosePartyMenuAfterText"]
        assert patch_messages == [sym["sText_InnatePatchDisabled"]]
        assert bytes(U.mem_read(p, 72)) == original and call("GetItemCountInBag", 37) == 1
        assert not r("gPartyMenuUseExitCallback")
    pack(91, 1)
    assert usepatch(0) == sym["Task_ClosePartyMenu"] and get(38) == 2
    assert call("GetItemCountInBag", 37) == 1 and not call("GetItemCountInBag", 91)
    passed("Innates off blocks every eligible trainer and keeps the hub Patch with a dedicated message")
    init()
    call("SetDefaultFontsPointer")
    assert call("Rogue_IsItemEnabled", 37) and r("gItemIconTable", 8, 8 * 37) == r(
        "gItemIconTable", 8, 8 * 91
    )
    assert call("ItemId_GetPocket", 37) == call("ItemId_GetPocket", 91)
    assert call("ItemId_GetPrice", 37) == 7000
    assert (
        max(
            call("GetStringWidth", 1, sym["gAbilityNames"] + 17 * i, 0)
            for i in range(1, ids["ABILITIES_COUNT"])
        )
        < 104
    )
    assert call("GetStringWidth", 1, sym["sText_InnateLocked"], 0) <= 40
    passed(
        "item enabled, icon, palette, pocket, price, summary name and label widths"
    )
    w("sMonSummaryScreen", pc, 4)
    for (
        name
    ) in "AddWindow FillWindowPixelBuffer SetStandardWindowBorderStyle CopyWindowToVram".split():
        hook(name, lambda: 0)
    # Capture actual arguments at the renderer boundary.
    printed = []

    def call_width(line):
        return sum(r("gFontNormalLatinGlyphWidths", 1, c) for c in line)

    def capture():
        sp = U.reg_read(UC_ARM_REG_SP)
        # Scrolling descriptions are clipped into a temporary first-line buffer.  # SUMMARY_SCROLLING
        # Read the rendered prefix now, while the printer argument is live.
        if U.reg_read(UC_ARM_REG_R3) == 48:
            rendered = bytes(U.mem_read(r(sp + 16, 4), 145)).split(b"\xff")[0]
            expected_ptr = r("sSummaryAbilityDescriptions", 4, 4 * ab) or r(
                "gAbilityDescriptionPointers", 4, 4 * ab
            )
            expected = bytes(U.mem_read(expected_ptr, 145)).split(b"\xff")[0]
            assert rendered and expected.startswith(rendered)
            assert rendered == expected or call_width(rendered) >= 144
        printed.append(
            (
                U.reg_read(UC_ARM_REG_R3),
                r(sp + 16, 4),
                tuple(U.mem_read(r(sp + 8, 4), 3)),
            )
        )

    hook("AddTextPrinterParameterized4", capture)

    preview_rows = []

    def capture2():
        preview_rows.append((U.reg_read(UC_ARM_REG_R1), U.reg_read(UC_ARM_REG_R3), r(U.reg_read(UC_ARM_REG_SP), 4)))
        text = U.reg_read(UC_ARM_REG_R2)
        printed.append(bytes(U.mem_read(text, 96)).split(b"\xff")[0])

    hook("AddTextPrinterParameterized", capture2)
    U.ctl_flush_tb()
    for ot, ab in [(new, A("TECHNICIAN")), (0, 312)]:
        make("SALAMENCE" if ot else "VOLCARONA", ot, pc + 12)
        for active in (False, True):
            if active:
                assert unlock(pc + 12)
            printed.clear()
            call("PrintMonAbilityName")
            call("PrintMonAbilityDescription")
            assert (
                32,
                sym["gAbilityNames"] + 17 * ab,
                (0, 6, 5) if active else (0, 2, 4),
            ) in printed, printed
            assert any(
                y == 48 and colors == ((0, 1, 2) if active else (0, 2, 4))
                for y, _, colors in printed
            )
            assert len(printed) == 4 if active else len(printed) == 5
    passed(
        "summary renders correct name, description, colors and label for custom & normal, locked & active"
    )
    for ot, key in [(new, "sText_UniqueMonInnate"), (old, "sText_UniqueMonAbility")]:
        a = call("RogueGift_GetDynamicUniqueMon", 0)
        w(a, ot, 4)
        w(a + 4, overrides[ot], 4)
        w(a + 8, S("SALAMENCE") | (32 << 11), 4)
        printed.clear()
        call("PrintUniqueMonInfoToWindow", 1, 0)
        assert len(printed) == 5 and printed[1].startswith(
            bytes(U.mem_read(sym[key], 6))
        ), printed
        assert (
            bytes(U.mem_read(sym["gAbilityNames"] + 17 * A("TECHNICIAN"), 10))
            in printed[1]
        )
        # Field grey 3 is now the text shadow. The locked innate uses
        # the muted silver at 15. The custom ability keeps its mint.
        assert bytes((0xFC, 0x01, 15 if ot == new else 6)) in printed[1]
        pal = sym["gKleenWindowPalette"]
        assert r(pal + 30, 2) != r(pal + 2, 2) and r(pal + 30, 2) != r(pal + 6, 2)
        original_lines = printed[:]
        w(settings, no_innates, 4)
        printed.clear()
        call("PrintUniqueMonInfoToWindow", 1, 0)
        assert printed == (original_lines[:1] + original_lines[2:] if ot == new else original_lines)
        assert r(a + 4, 4) == overrides[ot]
        w(settings, 0, 4)
    passed("Unique preview hides only the innate, keeping the primary ability and all three moves")

    # Maximum density, including the widest ability in the random pool.
    # Measure what the ARM renderer actually sends to the font engine.
    w(a + 4, A("NEUTRALIZING_GAS") | (A("PIXILATE") << 9) | (3 << 18)
      | (20 << 20) | (1 << 26) | (2 << 27), 4)
    printed.clear()
    preview_rows.clear()
    assert call("PrintUniqueMonInfoToWindow", 1, 0) == 1
    assert len(preview_rows) == len(printed) == 7
    bottom = 0
    for (font, x, y), line in zip(preview_rows, printed):
        U.mem_write(sym["gStringVar4"], line + b"\xff")
        width = call("GetStringWidth", font, sym["gStringVar4"], 0)
        assert x >= 3 and x + width <= 117, (x, width, line)
        assert y >= bottom, (y, bottom, line)
        bottom = y + (16 if font == 1 else 12)
    assert bottom <= 96
    passed("unique window fits both traits, two boosts and three moves without overlap")

    # Both the game and Rogue difficulty editor have a task with this name.
    # Choose the game menu using its On/Off drawing routine as the anchor.
    menu_name = "Task_OptionMenuProcessInput"
    sym[menu_name] = min(
        (
            int(line.split()[0], 16)
            for line in run(["arm-none-eabi-nm", "-S", "emeraldrogue.elf"]).splitlines()
            if line.endswith(" " + menu_name)
        ),
        key=lambda addr: abs(addr - sym["OnOff_DrawChoices"]),
    )
    hook("SetGpuReg", lambda: 0)
    hook("FillWindowPixelRect", lambda: 0)
    U.ctl_flush_tb()
    init()
    running = 0
    make()
    make("SALAMENCE", new, e)
    make("CHARMANDER", 0, p + 72)
    assert unlock(p + 72)
    saved = get(79, p + 72)
    assert saved and get(83, p + 72)
    pack(37, 1)
    sb2 = r("gSaveBlockPlayerPtr", 4)
    before = bytes(U.mem_read(sb2, 64))
    party = bytes(U.mem_read(p, 432))
    enemy = bytes(U.mem_read(e, 432))
    assert not get(79) and not get(79, e)

    def press(key):
        # Task 4 is independent of task 0 used by the item callback.
        w("gMain", key, 2, 0x2E)
        call(menu_name, 4)
        w("gMain", 0, 2, 0x2E)

    def text_at(name):
        return bytes(U.mem_read(sym[name], 96)).split(b"\xff")[0]

    # Kleen | Enter each page via the real task so it sets the font and
    # row spacing. B must put the Start arrow back on the original label.
    cursor = sym["gTasks"] + 4 * 40 + 8
    assert ("sText_Cheats" in sym) == has_debug
    assert "sText_StartOption" not in sym and "sText_DebugMenu" not in sym
    arrow = text_at("gText_SelectorArrow3")

    def check_arrow(key, page, row, x=0):
        printed.clear()
        preview_rows.clear()
        press(key)
        assert (r(cursor + 2, 2), r(cursor, 2)) == (page, row)
        expected = (0, x, 12 * row) if page in (6, 7) else (1, x, 16 * row + 1)
        assert [pos for pos, text in zip(preview_rows, printed) if text == arrow] == [expected]

    def check_navigation(page, last):
        for key, expected in ((64, last), (128, 0), (128, 1), (64, 0),
                              (512, 0), (256, min(4, last)), (256, last),
                              (256, last), (512, max(last - 4, 0))):
            check_arrow(key, page, expected)

    # Enter Game and return once to initialize the root window.
    check_arrow(1, 1, 0)
    check_arrow(2, 0, 0)
    right_x = 104
    for label, x, end in (("sText_Gameplay", 8, right_x), ("sText_MinorTweaks", right_x + 8, 208)):
        assert preview_rows[printed.index(text_at(label))] == (1, x, 65)
        assert x + call("GetStringWidth", 1, sym[label], 0) <= end
    pages = [(1, 3), (2, 6), (3, 2), (4, 6), (6, 6)]
    if has_debug:
        pages.append((5, 4))
    check_navigation(0, len(pages))
    for parent_row, (page, last) in enumerate(pages):
        w(cursor, parent_row, 2)
        check_arrow(1, page, 0)
        check_navigation(page, last)
        check_arrow(2, 0, parent_row)
    w(cursor, 0, 4)
    check_arrow(256, 0, 4)
    check_arrow(16, 0, 4, right_x)
    check_arrow(16, 0, 4, right_x)
    check_arrow(1, 7, 0)
    check_navigation(7, 5)
    check_arrow(2, 0, 4, right_x)
    check_arrow(64, 0, 3)
    check_arrow(128, 0, 4)
    assert bytes(U.mem_read(sb2, 64)) == before
    passed("Options arrow follows every page, both columns, wrap, shoulder jump and return")

    # Open each column. Every input preserves the other page's settings
    # and an unknown flag from a future build.
    flags = sb2 + 3272
    w(flags, 1 << 31, 4)
    value_x = 132
    assert 8 + call("GetStringWidth", 1, sym["gText_BattleSceneKey"], 0) + 8 <= value_x
    assert value_x + call("GetStringWidth", 0, sym["sText_GimmickKey"], 0) <= 208
    on_text = text_at("gText_BattleSceneOn")
    off_text = text_at("gText_BattleSceneOff")
    normal_text = text_at("sText_GimmickNormal")

    def check_layout(labels, values):
        for row, label in enumerate((*labels, "gText_OptionMenuCancel")):
            font, x, y = preview_rows[printed.index(text_at(label))]
            assert (font, x, y) == (0, 8, 12 * row)
            assert x + call("GetStringWidth", font, sym[label], 0) + 8 <= value_x, label
        assert [(pos, text) for pos, text in zip(preview_rows, printed) if text in values] == [
            ((0, value_x, row * 12), value) for row, value in enumerate(values)
        ]

    def check_hint(name, index=-1):
        assert printed[index] == text_at(name), name
        font, x, y = preview_rows[index]
        assert x + call("GetStringWidth", font, sym[name], 0) <= 208, name
        assert font == 0 and y >= 6 * 12 and y + 24 <= 112

    check_arrow(16, 0, 4, right_x)
    check_arrow(1, 7, 0)
    # Kleen | Toggle each personal field with the same keys as the older
    # options. Preserve an unknown high bit and carry the last choice
    # across a visit to Gameplay to catch crossed switches after reopening.
    minor_labels = ("sText_IllusionBoost", "sText_SpeedBall", "sText_IceCharge",
                    "sText_TurboblazeSun", "sText_TeravoltTerrain")
    minor_bits = (1, 2, 256, 512, 1024)
    check_layout(minor_labels, [on_text] * len(minor_labels))
    for row, bit in enumerate(minor_bits):
        check_hint(minor_labels[row] + "Help", -1 if row else -2)
        press(16)
        assert r(flags, 4) == (1 << 31) | bit
        assert printed[-1] == off_text
        if bit != minor_bits[-1]:
            press(32)
            assert r(flags, 4) == 1 << 31
            press(128)
    check_arrow(2, 0, 4, right_x)
    check_arrow(32, 0, 4)
    check_arrow(1, 6, 0)
    gameplay_labels = ("sText_PlayWithInnate", "sText_AllGimmicks", "sText_GimmickScope",
                       "sText_UnlimitedTeraOrb", "sText_FlexibleZCrystals")
    check_layout((*gameplay_labels, "sText_RestoreUnlocks"), [on_text, off_text, normal_text, off_text, off_text])
    check_hint("sText_PlayWithInnateHelp", -2)
    assert get(79, p + 72) == saved and not get(79) and not get(79, e)
    press(16)
    assert r(flags, 4) == (1 << 31) | minor_bits[-1] | no_innates and printed[-1] == off_text
    assert not get(79, p + 72) and get(83, p + 72)
    check_arrow(2, 0, 4)
    check_arrow(16, 0, 4, right_x)
    check_arrow(1, 7, 0)
    check_layout(minor_labels, [on_text] * (len(minor_labels) - 1) + [off_text])
    for _ in minor_labels[1:]:
        press(128)
    press(32)
    assert r(flags, 4) == (1 << 31) | 128 and printed[-1] == on_text
    check_arrow(2, 0, 4, right_x)
    check_arrow(32, 0, 4)
    check_arrow(1, 6, 0)
    check_layout((*gameplay_labels, "sText_RestoreUnlocks"), [off_text, off_text, normal_text, off_text, off_text])
    press(32)
    assert r(flags, 4) == 1 << 31 and printed[-1] == on_text
    assert bytes(U.mem_read(p, 432)) == party and bytes(U.mem_read(e, 432)) == enemy
    assert get(79, p + 72) == saved and get(83, p + 72)

    hint = "sText_AllGimmicksHelp"
    assert text_at(hint) not in printed
    press(128)
    check_hint(hint)
    press(16)
    assert r(flags, 4) == (1 << 31) | 4
    assert printed[-1] == text_at("gText_BattleSceneOn")
    press(128)
    check_hint("sText_GimmickNormalHelp")
    for key, scope in ((16, 1), (16, 2), (16, 3), (16, 0), (32, 3)):
        press(key)
        assert r(flags, 4) == (1 << 31) | 4 | (scope << 3)
        label = ("sText_GimmickNormal", "sText_GimmickKey", "sText_GimmickTrainers", "sText_GimmickAll")[scope]
        assert printed[-2] == text_at(label)
        font, x, y = preview_rows[-2]
        assert x + call("GetStringWidth", font, sym[label], 0) <= 208
        check_hint(label + "Help")
    orb_hint = "sText_UnlimitedTeraOrbHelp"
    assert text_at(orb_hint) not in printed
    press(128)
    check_hint(orb_hint)
    press(16)
    assert r(flags, 4) == (1 << 31) | 4 | (3 << 3) | (1 << 5)
    assert printed[-1] == text_at("gText_BattleSceneOn")
    crystal_hint = "sText_FlexibleZCrystalsHelp"
    assert text_at(crystal_hint) not in printed
    press(128)
    check_hint(crystal_hint)
    press(16)
    assert r(flags, 4) == (1 << 31) | 4 | (3 << 3) | (1 << 5) | (1 << 6)
    assert printed[-1] == text_at("gText_BattleSceneOn")
    press(2)
    printed.clear()
    press(1)
    assert printed.count(text_at("gText_BattleSceneOn")) == 4
    assert text_at("sText_GimmickAll") in printed
    assert text_at(hint) not in printed
    assert text_at(orb_hint) not in printed
    assert text_at(crystal_hint) not in printed
    press(128)
    press(32)
    assert r(flags, 4) == (1 << 31) | (3 << 3) | (1 << 5) | (1 << 6)
    assert printed[-1] == text_at("gText_BattleSceneOff")
    press(128)
    press(16)
    assert r(flags, 4) == (1 << 31) | (1 << 5) | (1 << 6)
    check_hint("sText_GimmickNormalHelp")
    press(128)
    check_hint(orb_hint)
    press(32)
    assert r(flags, 4) == (1 << 31) | (1 << 6)
    assert printed[-1] == text_at("gText_BattleSceneOff")
    press(128)
    check_hint(crystal_hint)
    press(32)
    assert r(flags, 4) == 1 << 31
    assert printed[-1] == text_at("gText_BattleSceneOff")
    press(2)
    assert r("gTasks", 2, 4 * 40 + 8) == 4
    assert bytes(U.mem_read(sb2, 64)) == before
    passed("Gameplay and Minor Tweaks settings, defaults, help, persistence and layout")

    # The title screen shares this task, but cannot repair a save. In
    # the hub, a fresh confirmation is required even after cancellation.
    old_return = r("gMain", 4, 8)
    repairs = []
    hook("RogueQuest_CanManage", lambda: int(not running))
    hook("RogueQuest_RestoreUnlocks", lambda: repairs.append(1) or 0)
    U.ctl_flush_tb()
    w("gMain", 0, 4, 8)
    check_arrow(1, 6, 0)
    check_arrow(64, 6, 6)
    check_arrow(64, 6, 5)
    check_hint("sText_RestoreHubOnly")
    press(1)
    assert not repairs
    w("gMain", sym["CB2_ReturnToFieldWithOpenMenu"] + 1, 4, 8)
    check_arrow(128, 6, 6)
    check_arrow(64, 6, 5)
    check_hint("sText_RestoreUnlocksHelp")
    press(1)
    check_hint("sText_ConfirmRepair")
    press(2)
    check_hint("sText_RestoreUnlocksHelp")
    press(1)
    press(128)
    assert not repairs and r(cursor, 2) == 5
    press(1)
    check_hint("sText_RepairClean")
    assert len(repairs) == 1
    check_arrow(2, 0, 4)

    # A hub confirmation must expire if the run starts before the
    # second press. Release replaces the repair action with Cancel,
    # while Debug keeps the explanation and still refuses to repair.
    check_arrow(1, 6, 0)
    check_arrow(64, 6, 6)
    check_arrow(64, 6, 5)
    press(1)
    check_hint("sText_ConfirmRepair")
    running = 1
    check_arrow(1, 6, 5)
    assert not r(cursor + 8, 2) and len(repairs) == 1
    assert (text_at("sText_RestoreUnlocks") in printed) == has_debug
    check_arrow(2, 0, 4)
    check_arrow(1, 6, 0)
    assert (text_at("sText_RestoreUnlocks") in printed) == has_debug
    check_navigation(6, 6 if has_debug else 5)
    check_arrow(2, 0, 4)
    running = 0
    w("gMain", old_return, 4, 8)
    passed("Quest repair requires an open hub save and a second confirmation")
    passed("Quest repair is hidden during Release runs and blocked in both builds")

    # Kleen | Drive the real Gameplay task and Fight eligibility against the
    # same save. No simulated unlocks, hand-written flags or forced choices.
    # This fixture is a wild battle with an uncharged Orb and Dragon Ascent.
    battle_mon = bytes(U.mem_read(sym["gBattleMons"], 96))
    make("RAYQUAZA")
    mon(0, "RAYQUAZA", "AIR_LOCK")
    setv(9, 377)  # Flyinium Z
    w("gBattleMons", 377, 2, 48)
    w("gBattleMons", M("DRAGON_ASCENT"), 2, 12)
    w("gBattleMons", 5, 1, 37)
    call("InitHeap", 0x2019000, 0x10000)
    for key_item in (714, 715, 716, 783):  # Key Stone, Z-Power Ring, Band, Orb
        assert call("AddBagItem", key_item, 1)
    mega, z_move, max_move, tera = 1, 4, 8, 16

    def fight(expected):
        call("GetUsableZMoves", 0, sym["gBattleMons"] + 12)
        actual = call("GetMoveGimmickOptions", 0, 0)
        assert actual == expected, (hex(r(flags, 4)), actual, expected)

    press(1)
    fight(z_move)
    press(128)
    press(16)   # All Gimmicks On
    press(128)
    press(16)   # Key Trainers
    fight(0)
    press(16)   # Trainers
    fight(0)
    press(16)   # All
    fight(z_move)
    press(128)
    press(128)
    press(16)   # Flexible Gimmick Items On
    fight(mega | z_move | max_move)
    press(64)
    press(16)   # Unlimited Tera Orb On
    fight(mega | z_move | max_move | tera)

    # Kleen | The C test cartridge permits every G-Max form. Check the actual
    # party's G-Max Factor on the normal ROM with the same Gameplay settings.
    ray = bytes(U.mem_read(p, 72))
    ray_battle = bytes(U.mem_read(sym["gBattleMons"], 96))
    make("CHARIZARD")
    mon(0, "CHARIZARD", "BLAZE")
    setv(9, 304)  # Charizardite X
    w("gBattleMons", 304, 2, 48)
    w("gBattleMons", M("EMBER"), 2, 12)
    for factor, move in ((0, "MAX_FLARE"), (1, "G_MAX_WILDFIRE")):
        setv(67, factor)  # MON_DATA_GIGANTAMAX_FACTOR
        fight(mega | max_move | tera)
        assert call("GetMaxMoveForSelection", 0, M("EMBER")) == M(move)
        assert get(9) == 304
    # Mastery grants access for the line without setting the individual bit.
    block_size = next(int(line.split()[1], 16) for line in symbols if line.endswith(" gSaveBlockRogue"))
    block = bytes(U.mem_read(sym["gSaveBlockRogue"], block_size))
    setv(67, 0)
    call("RogueQuest_SetMonMasteryFlag", S("CHARIZARD"))
    assert call("RogueQuest_GetMonMasteryFlag", S("CHARIZARD"))
    fight(mega | max_move | tera)
    assert call("GetMaxMoveForSelection", 0, M("EMBER")) == M("G_MAX_WILDFIRE")
    assert get(67) == 0 and get(9) == 304
    U.mem_write(sym["gSaveBlockRogue"], block)
    U.mem_write(p, ray)
    U.mem_write(sym["gBattleMons"], ray_battle)
    passed("A Charizardite holder offers Mega, Max and Tera and respects G-Max Factor and mastery")
    press(64)
    press(64)
    press(32)   # All Gimmicks Off leaves one of the encounter's Max/Tera pair.
    call("GetUsableZMoves", 0, sym["gBattleMons"] + 12)
    assert call("GetMoveGimmickOptions", 0, 0) in (mega | z_move | max_move, mega | z_move | tera)
    press(16)
    fight(mega | z_move | max_move | tera)
    press(128)
    press(128)
    press(32)
    fight(mega | z_move | max_move)
    press(128)
    press(32)
    fight(z_move)
    press(64)
    press(64)
    press(16)   # Normal
    press(64)
    press(32)   # All Gimmicks Off
    press(2)
    assert r(flags, 4) == 1 << 31
    U.mem_write(p, party)
    U.mem_write(sym["gBattleMons"], battle_mon)
    call("ClearQueuedZMove", 0)
    passed("Real Gameplay inputs restrict and restore the four Fight icons on a Flyinium Z holder")

    # Kleen | Release locks both pages during runs. Debug can change every
    # row. Cancel must return to the same column with no changes to the save.
    running = 1
    for page, title, labels, bits in (
        (6, "sText_Gameplay", gameplay_labels, (128, 4, 8, 32, 64)),
        (7, "sText_MinorTweaks", minor_labels, minor_bits),
    ):
        if page == 7:
            check_arrow(16, 0, 4, right_x)
        check_arrow(1, page, 0)
        if not has_debug:
            title += "Locked"
        assert text_at(title) in printed
        assert call("GetStringWidth", 1, sym[title], 0) <= 200
        for row, (label, bit) in enumerate(zip(labels, bits)):
            name = "sText_GimmickNormalHelp" if bit == 8 else label + "Help"
            check_hint(name, -1 if row else -2)
            count = len(printed)
            press(16)
            assert r(flags, 4) == (1 << 31) | (bit if has_debug else 0)
            press(32)
            assert r(flags, 4) == 1 << 31
            if not has_debug:
                assert len(printed) == count
            press(128)
        if page == 6 and has_debug:
            check_hint("sText_RestoreHubOnly")
            press(1)
            assert len(repairs) == 1
            press(128)
        check_hint("sText_OptionCancelHelp")
        check_arrow(1, 0, 4, right_x if page == 7 else 0)
        assert len(repairs) == 1
    check_arrow(32, 0, 4)
    passed("Gameplay and Minor Tweaks lock and help for all ten options during runs")

    # Bit three is the first unused bit after the old Debug shortcuts.
    # A Release ROM must still charge when it opens a Debug save.
    prefs = sb2 + 3276
    old_prefs = r(prefs, 4)
    legacy = (1 << 31) | 7
    assert ("sText_FreeSafariLegends" in sym) == has_debug
    w(prefs, legacy, 4)
    call("Rogue_AnyLegendsInSafari")
    price = r("gSpecialVar_0x8009", 2)
    assert price > 0
    w(prefs, legacy | 8, 4)
    call("Rogue_AnyLegendsInSafari")
    assert r("gSpecialVar_0x8009", 2) == (0 if has_debug else price)
    assert r(prefs, 4) == legacy | 8
    w(prefs, old_prefs, 4)
    passed("Safari statue charges in Release even when the Debug waiver is saved")

    if has_debug:
        def select_toggle():
            # Cheats follows the shared Gameplay row. Back returns to the previous selection.
            for _ in range(5 - r("gTasks", 2, 4 * 40 + 8)):
                press(128)
            printed.clear()
            press(1)
            check_hint("sText_AllInnatesHelp", -2)
            press(64)
            check_hint("sText_OptionCancelHelp")
            press(128)
            check_hint("sText_AllInnatesHelp")
            for label in ("sText_AllInnates", "sText_AlwaysCatch", "sText_KeepFainted", "sText_FreeSafariLegends"):
                assert text_at(label) in printed, printed
            assert r("gTasks", 2, 4 * 40 + 8) == 0

        select_toggle()
        assert text_at("gText_BattleSceneOff") in printed
        press(128)
        check_hint("sText_AlwaysCatchHelp")
        assert r("gTasks", 2, 4 * 40 + 8) == 1
        press(16)
        assert printed[-1] == text_at("gText_BattleSceneOn")
        catch_on = bytes(U.mem_read(sb2, 64))
        assert sum((a ^ b).bit_count() for a, b in zip(before, catch_on)) == 1
        assert not get(79) and not get(79, e)
        press(32)
        assert printed[-1] == text_at("gText_BattleSceneOff")
        assert bytes(U.mem_read(sb2, 64)) == before
        press(128)
        check_hint("sText_KeepFaintedHelp")
        press(16)
        keep_on = bytes(U.mem_read(sb2, 64))
        assert sum((a ^ b).bit_count() for a, b in zip(before, keep_on)) == 1
        assert keep_on != catch_on
        press(32)
        assert bytes(U.mem_read(sb2, 64)) == before
        w(prefs, legacy, 4)
        check_arrow(128, 5, 3)
        check_hint("sText_FreeSafariLegendsHelp")
        assert 8 + call("GetStringWidth", 1, sym["sText_FreeSafariLegends"], 0) + 8 <= value_x
        press(16)
        assert printed[-1] == on_text and r(prefs, 4) == legacy | 8
        call("Rogue_AnyLegendsInSafari")
        assert r("gSpecialVar_0x8009", 2) == 0
        press(32)
        assert printed[-1] == off_text and r(prefs, 4) == legacy
        call("Rogue_AnyLegendsInSafari")
        assert r("gSpecialVar_0x8009", 2) == price
        w(prefs, old_prefs, 4)
        check_arrow(64, 5, 2)
        passed("Free Safari Legends toggles independently and preserves legacy preferences")
        press(64)
        press(64)
        passed("100% Catch and Keep Fainted independent On/Off input")  # GUARANTEED_CATCH KEEP_FAINTED_RULES
        press(16)
        assert printed[-1] == text_at("gText_BattleSceneOn")
        on = bytes(U.mem_read(sb2, 64))
        assert sum((a ^ b).bit_count() for a, b in zip(before, on)) == 1
        press(2)
        assert state()[1:] == (312, 312, 0)
        assert state(e)[1:] == (A("TECHNICIAN"), A("TECHNICIAN"), 0)
        assert get(79, p + 72) == saved and get(83, p + 72)
        prior = r(flags, 4)
        # Kleen | Turn the Gameplay switch off with the cheat already On.
        # Its saved choice must survive and the help must explain how to resume it.
        check_arrow(64, 0, 4)
        check_arrow(1, 6, 0)
        press(16)
        assert r(flags, 4) == prior | no_innates and printed[-1] == off_text
        check_arrow(2, 0, 4)
        check_arrow(128, 0, 5)
        check_arrow(1, 5, 0)
        check_hint("sText_AllInnatesPaused", -2)
        assert not any(get(79, a) for a in (p, p + 72, e)) and get(83, p + 72)
        check_arrow(2, 0, 5)
        check_arrow(64, 0, 4)
        check_arrow(1, 6, 0)
        press(32)
        assert r(flags, 4) == prior and printed[-1] == on_text
        check_arrow(2, 0, 4)
        assert get(79) == 312 and get(79, e) == A("TECHNICIAN") and get(79, p + 72) == saved
        assert not call("GetInnateToUnlock", p) and not unlock()
        assert usepatch(0) == sym["Task_ClosePartyMenuAfterText"]
        assert call("GetItemCountInBag", 37) == 1
        for slot, ab in [(0, 312), (1, A("TECHNICIAN"))]:
            call("CopyMonAbilityAndTypesToBattleMon", slot)
            assert call("GetBattlerInnate", slot) == ab
        call("RogueSafari_CopyToSafariMon", p, pc + 400)
        assert not (r(pc + 406) & 128)
        assert bytes(U.mem_read(p, 432)) == party and bytes(U.mem_read(e, 432)) == enemy
        setv(37, 1)
        assert get(79) == 0
        setv(37, 0)
        make("SALAMENCE", new, pc + 12)
        w("sMonSummaryScreen", pc, 4)
        printed.clear()
        call("PrintMonAbilityName")
        call("PrintMonAbilityDescription")
        assert (32, sym["gAbilityNames"] + 17 * A("TECHNICIAN"), (0, 6, 5)) in printed
        assert any(
            y == 32 and ptr == sym["sText_InnateGlobal"] for y, ptr, colors in printed
        )
        call("SetDefaultFontsPointer")
        assert call("GetStringWidth", 1, sym["sText_InnateGlobal"], 0) <= 40
        assert call("GetStringWidth", 1, sym["sText_AllInnates"], 0) <= 116
        assert call("GetStringWidth", 1, sym["sText_AlwaysCatch"], 0) <= 116
        assert call("GetStringWidth", 1, sym["sText_KeepFainted"], 0) <= 116
        for label in ("sText_IllusionBoost", "sText_SpeedBall"):
            assert call("GetStringWidth", 1, sym[label], 0) <= 116
        unique = call("RogueGift_GetDynamicUniqueMon", 0)
        w(unique, new, 4)
        w(unique + 4, overrides[new], 4)
        w(unique + 8, S("SALAMENCE") | (32 << 11), 4)
        printed.clear()
        call("PrintUniqueMonInfoToWindow", 1, 0)
        assert printed[1].startswith(
            bytes(U.mem_read(sym["sText_UniqueMonInnateGlobal"], 10))
        )
        assert bytes((0xFC, 0x01, 6)) in printed[1]  # All Innates is on.
        select_toggle()
        assert text_at("gText_BattleSceneOn") in printed
        press(32)
        assert printed[-1] == text_at("gText_BattleSceneOff")
        assert bytes(U.mem_read(sb2, 64)) == before
        assert state()[1:] == (0, 312, 0) and not get(79, e)
        assert get(79, p + 72) == saved and get(83, p + 72)
        assert bytes(U.mem_read(p, 432)) == party and bytes(U.mem_read(e, 432)) == enemy
        assert call("GetInnateToUnlock", p) == 312
        for slot in (0, 1):
            call("CopyMonAbilityAndTypesToBattleMon", slot)
            assert not call("GetBattlerInnate", slot)
        passed(
            "All Innates menu input, both sides, custom, locked, permanent, egg, Safari, item and summary"
        )

    else:
        # A profile saved in debug may still have all cheats switched on.
        # Reading those options and visiting the menu must leave it intact.
        w(sb2 + 25, r(sb2 + 25) | 0x0B)
        press(1)
        press(2)
        assert r(sb2 + 25) & 0x0B == 0x0B
        assert not get(79) and not get(79, e)
        assert get(79, p + 72) == saved and get(83, p + 72)
        assert call("GetInnateToUnlock", p) == 312
        for slot in (0, 1):
            call("CopyMonAbilityAndTypesToBattleMon", slot)
            assert not call("GetBattlerInnate", slot)
        passed("Release ignores saved All Innates and preserves permanent unlocks")

    running = 0
    # Verify suppression with the override or a permanent unlock.  # TRAIT_SUPPRESSION DUAL_ABILITY_LOGIC
    if has_debug:
        press(16)
    make("KYUREM_BLACK", 0, e)
    if not has_debug:
        assert unlock(e)
    call("CopyMonAbilityAndTypesToBattleMon", 1)
    assert call("GetBattlerInnate", 1) == A("VOLT_ABSORB")
    for ab in ("MOLD_BREAKER", "TERAVOLT", "TURBOBLAZE", "TRINITY_CORE"):
        w("gBattleMons", A(ab), 2, 32)
        assert not call("GetBattlerInnate", 1)
        w("gCurrentTurnActionNumber", 2)
        assert call("GetBattlerInnate", 1) == A("VOLT_ABSORB")
        w("gCurrentTurnActionNumber", 0)
    # Gas suppresses the attacker's main bypass. A live innate still
    # works under Gas, and switching innates off suppresses both sides.
    w("gBattlersCount", 4)
    mon(2, "WEEZING", "NEUTRALIZING_GAS")
    w("gBattleMons", A("MOLD_BREAKER"), 2, 32)
    w("gBattleMons", 0, 2, 70)
    assert not call("GetBattlerAbility", 0)
    assert call("GetBattlerInnate", 1) == A("VOLT_ABSORB")
    w("gBattleMons", A("BLAZE"), 2, 32)
    w("gBattleMons", A("MOLD_BREAKER"), 2, 70)
    assert not call("GetBattlerInnate", 1)
    w(settings, no_innates, 4)
    assert not call("GetBattlerInnate", 0) and not call("GetBattlerInnate", 1)
    w(settings, 0, 4)
    w("gBattleMons", 0, 2, 70)
    w("gBattlersCount", 2)
    w("gBattleMons", A("NEUTRALIZING_GAS"), 2, 32)
    assert call("IsNeutralizingGasOnField")
    assert not call("GetBattlerAbility", 1)
    assert call("GetBattlerInnate", 1) == A("VOLT_ABSORB")
    w("gBattleMons", A("BLAZE"), 2, 32)
    w("gStatuses3", 1 << 16, 4, 4)
    assert not call("GetBattlerAbility", 1)
    assert call("GetBattlerInnate", 1) == A("VOLT_ABSORB")
    passed(
        "Mold Breaker, Teravolt, Turboblaze, Neutralizing Gas and Gastro Acid checks"
    )

    # Kleen | Compare AI candidates without borrowing either side's chosen move.
    init()
    w("sBattler_AI", 1)
    resources = r("gBattleResources", 4)
    ai = r(resources + 5 * 4, 4)
    thinking = r(resources + 4 * 4, 4)
    w(thinking + 2, M("SCARY_FACE"), 2)
    w(ai + 42, 100, 2)
    w(ai + 44, 200, 2)
    own, foe = call("GetMovesArray", 1), call("GetMovesArray", 0)
    w(own, M("SCARY_FACE"), 2)
    w(foe, M("TACKLE"), 2)
    for classic in (False, True):
        w(settings, 2 if classic else 0, 4)
        for move in ("ELECTRO_BALL", "THUNDERBOLT"):
            w(own + 2, M(move), 2)
            assert call("ShouldLowerStat", 0, A("BLAZE"), 3) == (classic and move == "ELECTRO_BALL")
    w(ai, A("MYCELIUM_MIGHT"), 2)
    w(ai + 2, A("MYCELIUM_MIGHT"), 2)
    for move in ("TACKLE", "SCREECH"):
        w(foe, M(move), 2)
        assert call("AI_WhoStrikesFirst", 1, 0, M("SCARY_FACE")) == (move == "TACKLE")
        assert call("AI_WhoStrikesFirst", 1, 0, M("TACKLE")) == 0
    passed("AI speed checks distinguish classic Electro Ball and Mycelium Might status moves")


if __name__ == "__main__":
    test_innate_patch()
    test_gmax_forms()
