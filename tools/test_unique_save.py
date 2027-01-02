"""Run from source/ after building. Exercise the ARM ROM with emulated RAM,
BIOS primitives and an in-memory flash chip. Never opens a real save file.
"""

import re, subprocess, struct  # FOUR_SAVE_BLOCKS
from pathlib import Path
from rogue_test_report import passed  # BUILD_WORKFLOW
from unicorn import *
from unicorn.arm_const import *

root = Path(__file__).resolve().parents[1]
nm = "arm-none-eabi-nm"
syms = {}
option_helpers = {"SetMenuItemValue": [], "GetMenuItemValue": []}
input_handlers = []
for ln in subprocess.check_output(
    [nm, "-S", root / "emeraldrogue.elf"], text=True
).splitlines():
    p = ln.split()
    if len(p) == 4:
        if p[3] == "Task_HandleInput":
            input_handlers.append(int(p[0], 16))
        if p[3] in option_helpers:
            option_helpers[p[3]].append(int(p[0], 16))
        syms[p[3]] = (int(p[0], 16), int(p[1], 16))
    elif len(p) == 3:
        syms[p[2]] = (int(p[0], 16), 0)
U = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
try:
    U.ctl_set_cpu_model(UC_CPU_ARM_TI925T)
except:
    pass
for a, n in [
    (0x2000000, 0x40000),
    (0x3000000, 0x8000),
    (0x4000000, 0x10000),
    (0x5000000, 0x1000),
    (0x6000000, 0x20000),
    (0x7000000, 0x1000),
    # Debug ROMs write mGBA messages to the extended I/O registers.
    (0x4FFF000, 0x1000),
    (0x8000000, 0x2000000),
]:
    U.mem_map(a, n)
U.mem_write(0x8000000, (root / "emeraldrogue.gba").read_bytes())


def addr(n):
    return syms[n][0] if isinstance(n, str) else n


def w(n, x, size=4):
    U.mem_write(addr(n), int(x).to_bytes(size, "little"))


def r(n, size=4):
    return int.from_bytes(U.mem_read(addr(n), size), "little")


def mem(n, size):
    return bytes(U.mem_read(addr(n), size))


def call(n, *args):
    sp = 0x3007B00
    ret = 0x3007E00
    U.reg_write(UC_ARM_REG_SP, sp)
    U.reg_write(UC_ARM_REG_LR, ret | 1)
    for i, a in enumerate(args):
        if i < 4:
            U.reg_write(UC_ARM_REG_R0 + i, a)
        else:
            w(sp + (i - 4) * 4, a)
    try:
        U.emu_start(addr(n) | 1, ret, count=20000000)
    except UcError:
        print(
            n,
            args,
            "failed",
            hex(U.reg_read(UC_ARM_REG_PC)),
            hex(U.reg_read(UC_ARM_REG_LR)),
        )
        raise
    assert U.reg_read(UC_ARM_REG_PC) == ret, (n, hex(U.reg_read(UC_ARM_REG_PC)))
    return U.reg_read(UC_ARM_REG_R0)


def lz(a):
    assert r(a, 1) == 16, hex(a)
    length = r(a, 4) >> 8
    i = a + 4
    out = bytearray()
    while len(out) < length:
        flag = r(i, 1)
        i += 1
        for bit in range(7, -1, -1):
            if flag & (1 << bit):
                a1 = r(i, 1)
                a2 = r(i + 1, 1)
                i += 2
                n = (a1 >> 4) + 3
                d = ((a1 & 15) << 8 | a2) + 1
                for _ in range(n):
                    out.append(out[-d])
            else:
                out.append(r(i, 1))
                i += 1
            if len(out) == length:
                break
    return bytes(out)


def bios(uc, irq, user):
    pc = U.reg_read(UC_ARM_REG_PC)
    swi = r(pc - 2, 1)
    a, b, c = [U.reg_read(UC_ARM_REG_R0 + i) for i in range(3)]
    if swi in [11, 12]:
        n = c & 0x1FFFFF
        unit = 4 if swi == 12 or c & (1 << 26) else 2
        n = (n + 7) & ~7 if swi == 12 else n
        data = mem(a, unit) * n if c & (1 << 24) else mem(a, n * unit)
        U.mem_write(b, data)
    elif swi in [17, 18]:
        U.mem_write(b, lz(a))
    elif swi in [6, 7]:
        if swi == 7:
            a, b = b, a
        a = struct.unpack("<i", struct.pack("<I", a))[0]
        b = struct.unpack("<i", struct.pack("<I", b))[0]
        q = int(a / b) if b else 0
        U.reg_write(UC_ARM_REG_R0, q & 0xFFFFFFFF)
        U.reg_write(UC_ARM_REG_R1, (a - q * b) & 0xFFFFFFFF)
        U.reg_write(UC_ARM_REG_R3, abs(q))
    else:
        raise RuntimeError(("SWI", swi, hex(pc)))


U.hook_add(UC_HOOK_INTR, bios)
U.hook_add(
    UC_HOOK_MEM_INVALID, lambda u, k, a, s, v, d: print("bad address", hex(a)) or False
)
call("InitHeap", addr("gHeap"), 0x1C000)
for name in ["gSaveBlockWorld", "gSaveBlockPlayer", "gSaveBlockPc"]:
    w(name + "Ptr", addr(name))
call("SaveBlockRogue_UpdatePointers")
call("SaveBlockRogue_ClearData")
rb = r("gRogueProgressPtr")

# Bill's PC is opt-in. Test the actual ARM tracker, then restore both RAM
# regions so these seeded rolls cannot affect the save roundtrip below.
def check_exotic_tracking():
    snapshot = [(a, mem(a, n)) for a, n in ((0x2000000, 0x40000), (0x3000000, 0x8000))]
    flags = (root / "include/constants/flags.h").read_text()
    tracking = int(re.search(r"#define FLAG_ROGUE_TRACK_EXOTICS\s+(0x\w+)", flags)[1], 16)
    assert not call("FlagGet", tracking)
    for upgrade in range(4, 10):  # Unique Lab, both slots, Rare, Epic, Exotic
        call("RogueHub_SetUpgrade", upgrade, 1)
    first = call("RogueGift_GetDynamicUniqueMon", 0)

    def roll(seed, enabled, unlocked):
        call("RogueGift_ClearDynamicCustomMons")
        call("FlagSet" if enabled else "FlagClear", tracking)
        call("RogueHub_SetUpgrade", 9, unlocked)
        for rng in ("gRngValue", "gRng2Value", "gRngRogueValue"):
            w(rng, seed)
        call("RogueGift_RefreshUniquePC")
        families = [r(first + 12 * i + 8) & 2047 for i in range(5)]
        assert all(families) and len(set(families)) == 5, families
        return mem(first, 5 * 12), r("gRngValue")

    def exotics():
        return [i for i in range(5) if call("RogueGift_GetCustomMonRarity", r(first + 12 * i)) == 3]

    # The locked upgrade must give exactly the old list and RNG state even
    # if its preference bit was left on. Only future vacancies are affected.
    for seed in range(12):
        ordinary = roll(seed, False, True)
        assert not exotics() and ordinary == roll(seed, True, False)
        enabled = roll(seed, True, True)
        if exotics():
            break
    assert exotics()
    slot = first + exotics()[0] * 12
    family = r(slot + 8) & 2047
    mon = addr("gPlayerParty")
    call("RogueGift_CreateMon", r(slot), mon, family, 30, 31)
    owned = mem(mon, 72)
    rng_after_catch = r("gRngValue")
    for command in ("FlagClear", "FlagSet"):
        call(command, tracking)
        call("RogueGift_RefreshUniquePC")
        assert call("RogueGift_FindUnique", family) == slot
        assert mem(first, 5 * 12) == enabled[0] and r("gRngValue") == rng_after_catch
        assert mem(mon, 72) == owned
    assert roll(seed, False, True) == ordinary and roll(seed, True, True) == enabled
    for address, original in snapshot:
        U.mem_write(address, original)
    passed("Bill's PC preserves tracked and owned Exotics, gates new offers and avoids duplicate families")


check_exotic_tracking()

# Data labels are read from this exact source version.
md = {
    name: i
    for i, name in enumerate(
        re.findall(
            r"^\s*(MON_DATA_\w+),", (root / "include/pokemon.h").read_text(), re.M
        )
    )
}
print(
    "structure sizes",
    {
        k: syms[k][1]
        for k in ["gSaveBlockPlayer", "gSaveBlockWorld", "gSaveBlockPc", "gSaveBlockRogue", "gPlayerParty"]
    },
    "rogue",
    hex(rb),
    flush=True,
)
mon = addr("gPlayerParty")
preview = mon + 72

# Read the current player name with a bounded terminator, even when full.
profile = addr("gSaveBlockPlayer")
name_field = md["MON_DATA_OT_NAME"]
name_out = 0x3006200
local_id = 0x12345678
w(profile + 10, local_id)
w(mon + 4, local_id)
w(preview + 4, local_id ^ 0x10000)  # same displayed ID, different full ID
assert not call("IsTradedMon", mon) and call("IsTradedMon", preview)
for name in (b"\xbb\xbc\xff\x00\x00\x00\x00", bytes(range(187, 194))):
    U.mem_write(profile, name + b"\xff")
    for getter, record in (("GetMonData", mon), ("GetBoxMonData", preview)):
        U.mem_write(name_out, b"\x55" * 10)
        assert call(getter, record, name_field, name_out + 1) == 7
        assert mem(name_out, 10) == b"\x55" + name + b"\xff\x55"
    before = mem(mon, 144)
    call("SetMonData", mon, name_field, name_out)
    call("SetBoxMonData", preview, name_field, name_out)
    assert mem(mon, 144) == before and mem(profile, 8) == name + b"\xff"
assert not call("IsTradedMon", mon) and call("IsTradedMon", preview)
passed("Live player name, full trainer IDs, read-only setters and buffer guards")


def get(m, k):
    return call("GetMonData", m, md["MON_DATA_" + k], 0)


def check(m, active=0, masked=False):
    for k, v in [
        ("OT_ID", id),
        ("CUSTOM_ABILITY", 311),
        ("ABILITY", 311),
        ("INNATE_ID", 270),
        ("INNATE_ACTIVE", active),
        ("ABILITY_2", 270 if active and not masked else 0),
        ("CUSTOM_HP", 3),
        ("CUSTOM_SPEED", 3),
        ("CUSTOM_ATK", 0),
        ("CUSTOM_DEF", 0),
        ("TYPE1", 11),
        ("TYPE2", 13),
    ]:
        actual = get(m, k)
        assert actual == v, (k, actual, v)


id = 0xC0000000 | 57 | (85 << 10) | (33 << 20)
traits = 311 | (270 << 9) | (3 << 18) | (9 << 20) | (1 << 26) | (2 << 27)
# Charizard's species number is 6. All custom moves remain independent of equipped moves.
call("RogueGift_CreateWithTraits", id, traits, mon, 6, 50, 31)
check(mon)
assert [call("RogueGift_GetCustomMonMove", id, i) for i in range(3)] == [57, 85, 33]
assert call("RogueGift_GetCustomMonMoveCount", id) == 3
assert call("UnlockMonInnate", mon, 270) == 1
check(mon, 1)
p = call("GetIndividualMonPalette", mon, 6, 0, 0)
ordinary = call("GetMonSpritePalFromSpecies", 6, 0, 0)
assert lz(p) != lz(ordinary) and lz(p)[:2] == lz(ordinary)[:2]
passed(
    "dual traits, 3 move IDs, 2 types and 2 +30 boosts, activation and LZ palette",
)
# Forget the three unique moves; permanent IDs must still be offered by the relearner.
for j in range(3):
    call("SetMonMoveSlot", mon, 1, j)
out = addr("gEnemyParty")
n = call("GetMoveRelearnerMoves", mon, out)
assert set([57, 85, 33]) <= {r(out + 2 * j, 2) for j in range(n)}
passed("Forgotten custom moves still appear in the move relearner")
# Normal is type index zero and still must be treated as an explicit override.
call("RogueGift_CreateWithTraits", 0xC0000000 | 33, (1 << 18), preview, 6, 50, 31)
assert get(preview, "TYPE1") == 0 and get(preview, "CUSTOM_TYPE1") == 128
passed("Explicit Normal typing correctly preserves the override")

# Exercise actual quest callbacks, including a Normal override (type 0).
trigger = addr("gEnemyParty") + 3 * 72
w(trigger, trigger + 20)
w(trigger + 12, 1, 2)
w("gPlayerPartyCount", 1, 1)


def mastery(t):
    w(trigger + 20, t, 2)
    return call("QuestCondition_PartyOnlyContainsType", 0, trigger)


assert mastery(11) and mastery(13) and not mastery(10) and not mastery(2)
saved = mem(mon, 72)
U.mem_write(mon, mem(preview, 72))
assert mastery(0) and mastery(2) and not mastery(10)
U.mem_write(mon, saved)
w("gPlayerPartyCount", 2, 1)
assert call("QuestCondition_PartyContainsOnlyUniqueTypes", 0, trigger)
U.mem_write(preview, saved)
assert not call("QuestCondition_PartyContainsOnlyUniqueTypes", 0, trigger)
w("gPlayerPartyCount", 1, 1)
passed("Effective typing for Type Master and non-overlapping party quests")

call("RogueSafari_PushBoxMon", mon)
# Find record by its species; preview of Charizard devolves to Charmander.
idx = next(
    i for i in range(85) if r(rb + 528 + i * 32, 2) & 2047 == 6
)
call("RogueSafari_CreatePreview", preview, idx)
check(preview, 1)
assert get(preview, "SPECIES") == 4
passed(
    "Safari roundtrip (including devolving and active custom innate)"
)
# Kleen | Verify the locked generator first. Replay the same seeds after
# Z-A Royale to prove that only the two type bits change for every roll.
hub_defs = (root / "include/constants/rogue_hub.h").read_text()
first = int(re.search(r"#define HUB_UPGRADE_FIRST\s+(\d+)", hub_defs)[1])
lab = first + int(re.search(r"#define HUB_UPGRADE_LAB_UNIQUE_TYPINGS\s+\(HUB_UPGRADE_FIRST \+ (\d+)\)", hub_defs)[1])
temp = 0x3007F00
assert not call("RogueHub_HasUpgrade", lab)
w("gRngValue", 0x12345678)
w("gRng2Value", 0x87654321)
locked = []
for j in range(150):
    gift = call("RogueGift_CreateDynamicMonId", j % 3, 6, temp)
    assert r(temp) & (3 << 18) == 0
    locked.append((gift, r(temp)))
call("RogueHub_SetUpgrade", lab, 1)
assert call("RogueHub_HasUpgrade", lab)
w("gRngValue", 0x12345678)
w("gRng2Value", 0x87654321)
types = set()
stats = set()
abilityk = set()
for j in range(150):
    gift = call("RogueGift_CreateDynamicMonId", j % 3, 6, temp)
    raw = r(temp)
    assert (gift, raw & ~(3 << 18)) == locked[j]
    assert gift >> 30 == 3 and (raw >> 27) & 3 == j % 3
    count = ((raw >> 20) & 63).bit_count()
    assert count <= 2
    stats.add(count)
    types.add((raw >> 18) & 3)
    abilityk.add((bool(raw & 511), bool(raw & (511 << 9))))
    moves = [call("RogueGift_GetCustomMonMove", gift, i) for i in range(3)]
    assert len(set(m for m in moves if m)) == len([m for m in moves if m])
assert types == {0, 1, 2, 3} and stats == {0, 1, 2} and (True, True) in abilityk, (
    types,
    stats,
    abilityk,
)
passed(
    "Z-A Royale adds all four type combinations without changing 150 seeded Unique IDs, stats or abilities",
)
entry = call("RogueGift_GetDynamicUniqueMon", 0)
U.mem_write(entry, struct.pack("<III", id, traits, 6 | (123 << 11)))
header = rb - 20
assert mem(header, 4) == b"ROG9"
image_size = r(header + 6, 2)
pc = addr("gSaveBlockPc")
assert header == addr("gSaveBlockRogue") and image_size == syms["gSaveBlockRogue"][1]
regions = {"gSaveBlockPlayer": 1, "gSaveBlockWorld": 3, "gSaveBlockPc": 8, "gSaveBlockRogue": 3}
assert sum(regions.values()) == 15
for name, sectors in regions.items():
    free = 4084 * sectors - syms[name][1]
    assert free >= 0
    print(name, "free bytes", free)
assert mem(header, 20)[:6] == b"ROG9\x09\x00"
assert call("AddBagItem", 37, 2)
call("SaveBlockRogue_SaveHubStates")
assert call("SaveBlockRogue_GetHubBagItemIdAt", 0) == 37
assert call("SaveBlockRogue_GetHubBagItemQuantityAt", 0) == 2
call("ClearBag")
w("gRngRogueValue", 0x13274589)
w("gRogueRun", 0x1234, 2)
call("SaveBlockRogue_FormatForWriting")
image = mem(header, image_size)
call("SaveBlockRogue_ClearData")
w("gRngRogueValue", 0)
w("gRogueRun", 0, 2)
U.mem_write(header, image)
w(header + 4, 4, 2)
assert not call("SaveBlockRogue_FormatForReading")
assert r("gRngRogueValue") == 0 and r("gRogueRun", 2) == 0
U.mem_write(header, image)
assert call("SaveBlockRogue_FormatForReading")
# Reject both old colour layouts, even when total sizes still match.
for sizes in [(7168, 3544, 2444, 1128, 27152, 9724, 3272),
              (9216, 3544, 2444, 1128, 32672, 10748, 3784)]:
    U.mem_write(header, struct.pack("<4s8H", b"ROG8", 8, *sizes))
    assert not call("SaveBlockRogue_FormatForReading")
U.mem_write(header, image[:20])
w(pc + 136, 16, 1)  # retired wallpaper
assert call("GetBoxWallpaper", 0) == 0
for wallpaper in range(16):
    call("SetBoxWallpaper", 0, wallpaper)
    assert call("GetBoxWallpaper", 0) == wallpaper
passed("v9 header, rejection of both v8 layouts and all 16 ordinary wallpapers")
w(header + 14, 27156, 2)
assert not call("SaveBlockRogue_FormatForReading")
U.mem_write(header, image[:20])
assert r("gRngRogueValue") == 0x13274589 and r("gRogueRun", 2) == 0x1234
assert mem(header, image_size) == image
call("SaveBlockRogue_LoadHubStates")
assert call("GetItemCountInBag", 37) == 2
check(mon, 1)
assert mem(entry, 12) == struct.pack("<III", id, traits, 6 | (123 << 11))
call("RogueGift_CountDownDynamicCustomMons")
assert r(entry + 8) == 6 | (122 << 11)

call("RogueSafari_CreatePreview", preview, idx)
check(preview, 1)
passed("hub return, run data, Unique record and Safari roundtrip")

# Four independent marks share a byte with ribbons. Test both accessor paths.
assert syms["gPlayerParty"][1] == 6 * 72
box_count = int(re.search(r"#define TOTAL_BOXES_COUNT\s+(\d+)", (root / "include/global.h").read_text())[1])
assert 15 <= box_count <= 18
assert syms["gSaveBlockPc"][1] == 32672
assert not call("GetBoxedMonPtr", box_count, 0)
assert not call("GetBoxedMonPtr", 0, 30)
call("InitExtraBoxLabels")
for index in range(box_count):
    assert call("GetBoxedMonPtr", index, 0) == pc + 152 + index * 1800
    if index >= 15:
        name = call("GetBoxNamePtr", index)
        assert name == pc + 32552 + (index - 15) * 9
        assert b"\xff" in mem(name, 9)
        call("SetBoxWallpaper", index, 3)
        assert call("GetBoxWallpaper", index) == 3
mark = md["MON_DATA_MARKINGS"]
scratch = 0x3007000
box = call("GetBoxedMonPtr", 14, 29)
assert box + 60 == pc + 27152  # v8 slot 450 ends here
saved_mon = mem(mon, 72)
for label in ("CHAMPION_RIBBON", "WINNING_RIBBON", "VICTORY_RIBBON", "EFFORT_RIBBON"):
    w(scratch, 1, 1)
    call("SetMonData", mon, md["MON_DATA_" + label], scratch)
for value in range(16):
    w(scratch, value, 1)
    call("SetMonData", mon, mark, scratch)
    assert get(mon, "MARKINGS") == value
    assert call("GetBoxMonData", mon, mark, 0) == value
    U.mem_write(box, mem(mon, 60))
    w(scratch, 255 - value, 1)
    call("SetBoxMonData", box, mark, scratch)
    assert call("GetBoxMonData", box, mark, 0) == 15 - value
    call("BoxMonToMon", box, preview)
    assert get(preview, "MARKINGS") == 15 - value
    for label in ("CHAMPION_RIBBON", "WINNING_RIBBON", "VICTORY_RIBBON", "EFFORT_RIBBON"):
        assert get(preview, label) == 1
U.mem_write(mon, saved_mon)
w(scratch, 10, 1)
call("SetMonData", mon, mark, scratch)
check(mon, 1)
passed("All 16 marking combinations, party, PC and adjacent ribbons")

# Fill every visible box; reject the next mon without touching the Rogue save region.
pc = addr("gSaveBlockPc")
data = mem(header, image_size)
for i in range(box_count):
    for j in range(30):
        box = call("GetBoxedMonPtr", i, j)
        U.mem_write(box, mem(mon, 60))
assert call("IsPokemonStorageFull")
assert call("CopyMonToPC", mon) == 2
assert mem(header, image_size) == data
passed(
    f"Full PC capacity ({box_count * 30} mons), overflow rejection and independent Rogue data",
)

# Mock only physical I/O. Checksums, layout, slot selection, all 15 writes,
# and the game load callbacks execute in the compiled ROM.
flash = [bytearray(b"\xff" * 4096) for _ in range(32)]


# Flash byte programming and erase are function pointers in working RAM.
# Give each pointer a distinct hook so the link writer runs unchanged.
erase, program = 0x3007E10, 0x3007E20
w("EraseFlashSector", erase | 1)
w("ProgramFlashByte", program | 1)
writes = set()


def io_hook(uc, pc, size, data):
    sector, offset, dest, length = [uc.reg_read(UC_ARM_REG_R0 + i) for i in range(4)]
    assert sector < 32
    if pc != addr("ReadFlash"):
        writes.add(sector)
    if pc == erase:
        flash[sector][:] = b"\xff" * 4096
    elif pc == program:
        assert offset < 4096
        flash[sector][offset] &= dest & 255
    elif pc == addr("ReadFlash"):
        assert offset + length <= 4096
        uc.mem_write(dest, bytes(flash[sector][offset : offset + length]))
    else:
        flash[sector][:] = mem(offset, 4096)
    uc.reg_write(UC_ARM_REG_R0, 0)
    uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))


for func in ("ReadFlash", "ProgramFlashSectorAndVerify", erase, program):
    U.hook_add(UC_HOOK_CODE, io_hook, begin=addr(func), end=addr(func))
w("gFlashMemoryPresent", 1)
call("Save_ResetSaveCounters")
assert call("LoadGameSave", 0) == 0
# The difficulty menu and options menu both define these private helpers.
for name, candidates in option_helpers.items():
    option_helpers[name] = min(candidates, key=lambda a: abs(a - addr("OnOff_DrawChoices")))
menu = (root / "src/option_menu.c").read_text().split("// Menu items", 1)[1]
options = re.findall(r"^    (MENUITEM_\w+),", menu, re.M)
catch_opt = options.index("MENUITEM_ALWAYS_CATCH")
keep_opt = options.index("MENUITEM_KEEP_FAINTED")
illusion_opt = options.index("MENUITEM_ILLUSION_BOOST")
speed_opt = options.index("MENUITEM_SPEED_BALL")
gimmicks_opt = options.index("MENUITEM_ALL_GIMMICKS")
scope_opt = options.index("MENUITEM_GIMMICK_SCOPE")
unlimited_orb_opt = options.index("MENUITEM_UNLIMITED_TERA_ORB")
flexible_z_opt = options.index("MENUITEM_FLEXIBLE_Z_CRYSTALS")
play_with_innate_opt = options.index("MENUITEM_PLAY_WITH_INNATE")
ice_charge_opt = options.index("MENUITEM_ICE_CHARGE")
# Old profiles have a zeroed reserve. Keep the two cheat choices independent.
assert call(option_helpers["GetMenuItemValue"], illusion_opt) == 1
assert call(option_helpers["GetMenuItemValue"], speed_opt) == 1
assert call(option_helpers["GetMenuItemValue"], gimmicks_opt) == 0
assert call(option_helpers["GetMenuItemValue"], scope_opt) == 0
assert call(option_helpers["GetMenuItemValue"], unlimited_orb_opt) == 0
assert call(option_helpers["GetMenuItemValue"], flexible_z_opt) == 0
assert call(option_helpers["GetMenuItemValue"], play_with_innate_opt) == 1
assert call(option_helpers["GetMenuItemValue"], ice_charge_opt) == 1
# Kleen | Read the former "without" option directly from an old profile.
# The displayed value changes polarity, the unlocked mon and its save bit do not.
tweaks = profile + 3272
previous_flags = r(tweaks)
for disabled in (True, False):
    w(tweaks, previous_flags | (int(disabled) << 7))
    assert call(option_helpers["GetMenuItemValue"], play_with_innate_opt) == (not disabled)
    check(mon, 1, masked=disabled)
assert r(tweaks) == previous_flags
passed("Play with innate defaults to On and reads both legacy settings without changing unlocks")
call(option_helpers["SetMenuItemValue"], catch_opt, 0)
has_cheats = "sText_Cheats" in syms
if not has_cheats:
    w(profile + 25, r(profile + 25, 1) | 8, 1)  # Keep Fainted saved by debug.
call(option_helpers["SetMenuItemValue"], keep_opt, 1)
# Nonzero canaries in every tail. Keep them out of box data and legacy header.
tails = [addr(k) + syms[k][1] - 4 for k in regions]
for i, tail in enumerate(tails):
    w(tail, 0x12345000 + i)
slots = [list(range(14)) + [30], list(range(14, 28)) + [31]]
for counter in (1, 2):
    writes.clear()
    # Give each generation opposite settings to exercise damaged-slot fallback.
    call(option_helpers["SetMenuItemValue"], illusion_opt, counter == 1)
    call(option_helpers["SetMenuItemValue"], speed_opt, counter != 1)
    call(option_helpers["SetMenuItemValue"], gimmicks_opt, counter != 1)
    call(option_helpers["SetMenuItemValue"], scope_opt, 1 if counter == 1 else 3)
    call(option_helpers["SetMenuItemValue"], unlimited_orb_opt, counter == 1)
    call(option_helpers["SetMenuItemValue"], flexible_z_opt, counter != 1)
    call(option_helpers["SetMenuItemValue"], play_with_innate_opt, counter != 1)
    call(option_helpers["SetMenuItemValue"], ice_charge_opt, counter != 1)
    w("gRngRogueValue", counter * 100)
    assert call("TrySavingData", 0) == 1
    assert r("gSaveCounter") == counter
    assert writes == set(slots[counter % 2])


def load(status, counter):
    for name in (
        "gSaveBlockWorld",
        "gSaveBlockPlayer",
        "gSaveBlockPc",
        "gSaveBlockRogue",
        "gPlayerParty",
        "gRogueRun",
    ):
        U.mem_write(addr(name), bytes(syms[name][1]))
    w("gRngRogueValue", 0)
    result = call("LoadGameSave", 0)
    assert (result, r("gSaveCounter"), r("gRngRogueValue")) == (
        status,
        counter,
        counter * 100,
    ), (result, r("gSaveCounter"), r("gRngRogueValue"))
    if counter:
        assert call(option_helpers["GetMenuItemValue"], catch_opt) == 0
        assert call(option_helpers["GetMenuItemValue"], illusion_opt) == (counter == 1)
        assert call(option_helpers["GetMenuItemValue"], speed_opt) == (counter != 1)
        assert call(option_helpers["GetMenuItemValue"], gimmicks_opt) == (counter != 1)
        assert call(option_helpers["GetMenuItemValue"], scope_opt) == (1 if counter == 1 else 3)
        assert call(option_helpers["GetMenuItemValue"], unlimited_orb_opt) == (counter == 1)
        assert call(option_helpers["GetMenuItemValue"], flexible_z_opt) == (counter != 1)
        assert call(option_helpers["GetMenuItemValue"], play_with_innate_opt) == (counter != 1)
        assert call(option_helpers["GetMenuItemValue"], ice_charge_opt) == (counter != 1)
        assert call(option_helpers["GetMenuItemValue"], keep_opt) == has_cheats
        assert r(profile + 25, 1) & 8
        for i, tail in enumerate(tails):
            assert r(tail) == 0x12345000 + i
        check(mon, 1, masked=counter == 1)
        assert call("GetMonData", mon, name_field, name_out) == 7
        assert mem(name_out, 8) == bytes(range(187, 194)) + b"\xff"
        assert call("IsPokemonStorageFull")
        assert get(mon, "MARKINGS") == 10
        assert call("GetBoxMonData", call("GetBoxedMonPtr", 14, 29), mark, 0) == 10
        assert call("GetItemCountInBag", 37) == 2
        assert r(entry + 8) == 6 | (122 << 11)
        assert call("SaveBlockRogue_GetHubBagItemQuantityAt", 0) == 2


load(1, 2)
original = [bytes(x) for x in flash]
# Old sector signatures must never let a v8 PC load with the v9 offsets.  # FLASH_RECOVERY
for slot in slots:
    for i in slot:
        struct.pack_into("<I", flash[i], 4088, 0x8012068)
assert call("LoadGameSave", 0) == 0
for i, data in enumerate(original):
    flash[i][:] = data
load(1, 2)
passed("Rejected old v8 signatures and restored the saved catch option")  # RUN_CATCH_FLOW
for offset, mask in [(12, 1), (4084, 255), (4086, 1), (4088, 1), (4092, 2)]:
    flash[0][offset] ^= mask
    load(255, 1)
    flash[0][:] = original[0]
# Duplicate another sector, including its otherwise valid footer.
flash[0][:] = flash[1]
load(255, 1)
flash[0][:] = original[0]
# A bad version with a recomputed valid sector checksum must still be rejected.  # FLASH_RECOVERY
bad = next(flash[i] for i in slots[0] if flash[i][:4] == b"ROG9")
bad[bad.index(b"ROG9") + 4] ^= 1
total = sum(struct.unpack("<1021I", bad[:4084])) & 0xFFFFFFFF
struct.pack_into("<H", bad, 4086, (total + (total >> 16)) & 65535)
load(255, 1)
flash[31][0] ^= 1
load(2, 0)
passed(
    "Two flash slots, mixed counters, damaged data, ID, signature, checksum, duplicate, incompatible header and both slots corrupt"
)


def restore_original():
    for i, block in enumerate(original):
        flash[i][:] = block
    load(1, 2)


restore_original()
flash[30][:] = b"\xff" * 4096
load(255, 1)
restore_original()
# A power cut after any prefix of a save must leave the other slot valid.
w("gRngRogueValue", 300)
assert call("TrySavingData", 0) == 1
third = [bytes(block) for block in flash]
order = sorted(slots[1], key=lambda i: struct.unpack_from("<H", third[i], 4084)[0])
for i in slots[1]:
    flash[i][:] = original[i]
for i in order[:-1]:
    flash[i][:] = third[i]
    load(255, 2)
flash[order[-1]][:] = third[order[-1]]
load(1, 3)
passed("All 14 interrupted write positions and missing slot extension")  # FLASH_RECOVERY FOUR_SAVE_BLOCKS

# With an odd number of positions each slot visits every rotation over 30 saves.
hof = bytes((n * 17 + 7) % 256 for n in range(2 * 4084))
U.mem_write(addr("gDecompressionBuffer"), hof)
w("gRngRogueValue", 400)
assert call("TrySavingData", 3) == 1  # SAVE_HALL_OF_FAME
assert bytes(flash[28][:4084] + flash[29][:4084]) == hof
hof_sectors = [bytes(x) for x in flash[28:30]]
rotations = [set(), set()]
for counter in range(5, 35):
    writes.clear()
    slot = counter % 2
    # Give each generation opposite settings to exercise damaged-slot fallback.
    call(option_helpers["SetMenuItemValue"], illusion_opt, counter == 1)
    call(option_helpers["SetMenuItemValue"], speed_opt, counter != 1)
    w("gRngRogueValue", counter * 100)
    assert call("TrySavingData", 0) == 1
    assert writes == set(slots[slot])
    ids = [struct.unpack_from("<H", flash[i], 4084)[0] for i in slots[slot]]
    assert sorted(ids) == list(range(15))
    rotations[slot].add(ids[-1])
    assert flash[28:30] == hof_sectors
    load(1, counter)
assert all(len(rot) == 15 for rot in rotations)
U.mem_write(addr("gDecompressionBuffer"), bytes(len(hof)))
assert call("LoadGameSave", 3) == 1
assert mem("gDecompressionBuffer", len(hof)) == hof
passed("Both extension sectors carried every logical ID. Hall of Fame intact")

# The incremental writer commits one signature byte last. Arrange for that
# final byte to land in physical sector 31, then check both sides of commit.
restore_original()
w("gLastWrittenSector", 14, 2)
w("gRngRogueValue", 300)
w("gRogueRun", 0x1234, 2)
writes.clear()
assert call("LinkFullSave_Init") == 0
# A change to the live run between frames cannot alter the pending snapshot.
w("gRogueRun", 0x6789, 2)
for i in range(14):
    assert call("LinkFullSave_WriteSector") == 0
assert call("LinkFullSave_WriteSector") == 1
assert call("LinkFullSave_ReplaceLastSector") == 0
assert flash[31][4088] == 255 and writes == set(slots[1])
pending = bytes(flash[31])
assert call("LinkFullSave_SetLastSectorSignature") == 0
committed = bytes(flash[31])
assert committed[4088] != 255
flash[31][:] = pending
load(255, 2)
flash[31][:] = committed
load(1, 3)
assert r("gRogueRun", 2) == 0x1234
passed("Incremental snapshot isolation and final signature on sector 31")

# The first Debug roster inserted two trainers before all ordinary trainers.
# Exercise actual flash round trips in both builds. A run can have been saved
# by a different build than the one which generated its trainer schedule.
run_base, path_base = addr("gRogueRun"), addr("gRogueAdvPath")
for room, encounter in ((15, 7), (4, 7), (3, 643)):  # boss, miniboss, legendary
    for shift in (0, 2):
        restore_original()
        call("FlagSet", 0x20)
        call("Rogue_SetCurrentDifficulty", 5)
        # ARM layout of the persisted schedule, spectators, rival and team boss.  # TRAINER_ID_STABILITY
        trainers = {844 + 5 * 2: 7, 1014: 172, 1048: 175, 1110: 14, 1112: 201}
        for offset, trainer in trainers.items():
            w(run_base + offset, trainer + shift, 2)
        w(run_base + 1016, 0, 2)
        w(path_base + 556, room, 1)
        value = encounter + (shift if room != 3 else 0)
        w(path_base + 4, value, 2)
        call("VarSet", 0x40CE, value)
        call("VarSet", 0x4010, 326)  # Misty's graphics ID never moved.
        for trainer in (173, 175, 177):
            call("FlagClear", 0x500 + trainer)
        call("FlagSet", 0x500 + 175 + shift)
        for counter in (3, 4):  # second load must not migrate again
            w("gRngRogueValue", counter * 100)
            assert call("TrySavingData", 0) == 1
            load(1, counter)
            for offset, expected in trainers.items():
                assert r(run_base + offset, 2) == expected, (room, shift, counter, offset)
            assert r(run_base + 1016, 2) == 0
            assert r(path_base + 4, 2) == call("VarGet", 0x40CE) == encounter
            assert call("VarGet", 0x4010) == 326
            assert [call("FlagGet", 0x500 + i) for i in (173, 175, 177)] == [0, 1, 0]
passed("Stable and legacy Debug trainer IDs, room data and flags across two loads")  # TRAINER_ID_STABILITY

# Exercise the real quicksave menu and first-input callbacks. Skip window  # FLASH_RECOVERY FOUR_SAVE_BLOCKS
# rendering and observe which script would run. Drive the normal/forced
# saves from Python at the same points as Rogue_Manager.pory.
scripts = []


def menu_hook(uc, pc, size, data):
    if pc == addr("ScriptContext_SetupScript"):
        scripts.append(uc.reg_read(UC_ARM_REG_R0))
    uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))


for func in ("RemoveExtraStartMenuWindows", "HideStartMenu", "ScriptContext_SetupScript"):
    U.hook_add(UC_HOOK_CODE, menu_hook, begin=addr(func), end=addr(func))

restore_original()
call("FlagSet", 0x20)  # FLAG_ROGUE_RUN_ACTIVE
call("Rogue_SetCurrentDifficulty", 4)
assert call("StartMenuQuickSaveCallback") == 1
assert scripts[-1] == addr("Rogue_QuickSaveRun")
w("gRngRogueValue", 300)
assert call("TrySavingData", 0) == 1
for counter, valid in ((3, 1), (4, 0)):
    for name in ("gRogueLocal", "gRogueAdvPath", "sTemporaryPlayerParty", "sTemporaryEnemyParty"):
        U.mem_write(addr(name), bytes(syms[name][1]))
    load(1, counter)
    assert call("Rogue_IsRunActive") and call("Rogue_GetCurrentDifficulty") == 4
    w("gSpecialVar_0x8004", 255, 2)
    assert call("Rogue_OnProcessPlayerFieldInput") == 1
    assert scripts[-1] == addr("Rogue_QuickSaveLoad")
    assert r("gSpecialVar_0x8004", 2) == valid
    if valid:
        # The script forces a save after consuming the one-use flag.
        w("gRngRogueValue", 400)
        assert call("TrySavingData", 0) == 1
passed("Quicksave menu, restore at badge 4, forced save and second load rejected")  # FLASH_RECOVERY

# An overwrite may erase the two Hall of Fame sectors. It must leave the
# opposite slot's extension untouched even though it follows them physically.
restore_original()
writes.clear()
w("gRngRogueValue", 300)
assert call("TrySavingData", 4) == 1  # SAVE_OVERWRITE_DIFFERENT_FILE
assert writes == set(slots[1] + [28, 29])
assert flash[30] == original[30]
load(1, 3)

# Slot selection must work when the unsigned save counter rolls over.
w("gSaveCounter", 0xFFFFFFFE)
for seed in (111, 222):
    w("gRngRogueValue", seed)
    assert call("TrySavingData", 0) == 1
w("gRngRogueValue", 0)
assert call("LoadGameSave", 0) == 1
assert r("gSaveCounter") == 0 and r("gRngRogueValue") == 222
passed("Overwrite preserves the other extension. Save counter rollover")

# Execute Rogue's scatter script up to waitse, before the message window opens.
U.hook_add(UC_HOOK_CODE, menu_hook, begin=addr("PlaySE"), end=addr("PlaySE"))
U.ctl_flush_tb()
call("ClearBag")
call("UpdateBagItemsPointers")
call("Rogue_ResetSettingsToDefaults")
call("FlagSet", 0x20)
U.mem_write(addr("gRogueRun"), bytes(syms["gRogueRun"][1]))
room_type = addr("gRogueAdvPath") + 0x22C
encounters = addr("gRogueRun") + 12
grass, shiny, fire = 827 + 31, 827 + 38, 827 + 29
# Award real bag items from the results state of each Market blender.  # BAG_POKEBLOCKS
# Skip window drawing and queuing the item popup.
for name in ("ClearStdWindowAndFrameToTransparent", "PutWindowTilemap",
             "CopyWindowToVram", "Rogue_PushPopup_AddItem"):
    U.hook_add(UC_HOOK_CODE, menu_hook, begin=addr(name), end=addr(name))
U.ctl_flush_tb()
blender = 0x2010000  # unused heap space in this fixture
w("sBerryBlender", blender)
durin = 558
for flag, berries, reward in (("FlagSet", 20, 10), ("FlagClear", 70, 30)):
    call(flag, 0x340)  # FLAG_HIDE_LILYCOVE_CONTEST_HALL_BLEND_MASTER
    assert call("AddBagItem", durin, berries)
    before = call("GetItemCountInBag", grass)
    w(blender, 5, 1)
    w(blender + 78, 11000, 2)  # maxRPM
    w(blender + 116, durin, 2)
    w(blender + 118, berries, 2)
    w(blender + 256, 600)  # gameFrameTime
    call("PrintBlendingResults")
    assert not call("GetItemCountInBag", durin)
    assert call("GetItemCountInBag", grass) == before + reward
passed("Novice and Master blenders converted Durin Berries into bag items")  # BAG_POKEBLOCKS

ctx = 0x3006100


def scatter(item):
    call("VarSet", 0x402F, 0)
    assert call("Rogue_CanScatterPokeblock", item)
    assert call("ItemId_GetFieldFunc", item) == (addr("ItemUseOutOfBattle_Pokeblock") | 1)
    if item != grass:
        assert call("AddBagItem", item, 2)
    before = call("GetItemCountInBag", item)
    w("gSpecialVar_ItemId", item, 2)
    call("InitScriptContext", ctx, addr("gScriptCmdTable"), addr("gScriptCmdTableEnd"))
    call("SetupBytecodeScript", ctx, addr("Rogue_EventScript_ScatterPokeblockItem"))
    call("RunScriptCommand", ctx)
    assert call("VarGet", 0x402F) == item
    assert call("GetItemCountInBag", item) == before - 1

w(room_type, 1, 1)
original_species = (16, 19, 21, 39, 52)
U.mem_write(encounters, struct.pack("<5H", *original_species))
scatter(grass)
assert not call("Rogue_CanScatterPokeblock", shiny)
assert r("gSpecialVar_Result", 2) == 1
new_species = struct.unpack("<5H", mem(encounters, 10))
changed_slots = [s for s, old in zip(new_species, original_species) if s != old]
assert len(changed_slots) == 1
assert 12 in [call("RoguePokedex_GetSpeciesType", changed_slots[0], i) for i in (0, 1)]
before_shiny = mem(encounters, 10)
assert call("Rogue_GetShinyOdds", 0) == 400
scatter(shiny)
assert call("Rogue_GetShinyOdds", 0) == 200
assert r("gSpecialVar_Result", 2) == 1 and mem(encounters, 10) == before_shiny
w(room_type, 7, 1)
assert not call("Rogue_CanScatterPokeblock", shiny)
scatter(fire)
assert call("Rogue_TryAddHoneyTreePokeblock", fire) == 2
passed("Rogue route reroll, shiny scatter, Honey Tree and bag consumption")


# Kleen | Inspect the actual pools at selection time. A few random
# rewards cannot prove a particular item was excluded.
def check_run_patches():
    saved_flags, saved_room = r(tweaks), r(room_type, 1)
    saved_level, seed = call("Rogue_GetCurrentDifficulty"), r("gRngRogueValue")
    assert call("Rogue_IsRunActive")
    call("Rogue_SetCurrentDifficulty", 13)
    pools = []

    def pool(uc, pc, size, data):
        bits = addr("gRogueQueryBits")
        pools.append(tuple(bool(r(bits + item // 8, 1) & (1 << (item % 8))) for item in (37, 91)))

    hooks = []
    for name in ("RogueWeightQuery_CalculateWeights", "RogueMiscQuery_SelectRandomElement"):
        hooks.append(U.hook_add(UC_HOOK_CODE, pool, begin=addr(name), end=addr(name)))
    U.ctl_flush_tb()
    for disabled in (False, True):
        w(tweaks, (saved_flags & ~128) | (128 if disabled else 0))
        call("Rogue_OpenMartQuery", 4, ctx)  # Battle Enhancers
        call("RogueListQuery_Begin")
        shop = call("RogueListQuery_CollapseItems", 0, 0)
        stock = []
        while r(shop + len(stock) * 2, 2):
            assert len(stock) < 128
            stock.append(r(shop + len(stock) * 2, 2))
        assert (37 in stock) == (not disabled) and 91 in stock, stock
        call("RogueListQuery_End")
        call("Rogue_CloseMartQuery")
        pools.clear()
        for room in (1, 5):  # Route and team hideout
            w(room_type, room, 1)
            call("RandomiseItemContent", 13)
            w("gSpecialVar_0x8001", 37, 2)  # A pickup rolled before the toggle
            call("Rogue_DetermineItemPickupCount")
            assert r("gSpecialVar_0x8001", 2) == (91 if disabled else 37)
            assert r("gSpecialVar_0x8002", 2) == 1
        call("Rogue_BattleSim_WagerItem")
        assert pools == [(not disabled, True)] * 3, pools
    for handle in hooks:
        U.hook_del(handle)
    U.ctl_flush_tb()
    w(tweaks, saved_flags)
    w(room_type, saved_room, 1)
    w("gRngRogueValue", seed)
    call("Rogue_SetCurrentDifficulty", saved_level)


check_run_patches()
passed("Gameplay controls Innate Patches in shops, routes, hideouts, pending pickups and Battle Sim")


# Kleen | Munchlax always rolls Leftovers and Mew always rolls a Lum Berry.
# Check the actual party slots, including the slot past the encounter.
def check_wild_items():
    wild = addr("gEnemyParty")
    saved = mem(wild, 6 * 72)
    flags, room, seed = r("gBattleTypeFlags"), r(room_type, 1), r("gRngValue")
    assert call("Rogue_IsRunActive")
    call("SeedRng", 123)
    rng_after = [r("gRngValue")]
    for _ in range(2):
        call("Random")
        rng_after.append(r("gRngValue"))

    def roll(battle, species, expected, draws, preset=0, area=1):
        U.mem_write(wild, bytes(6 * 72))
        for i, sp in enumerate(species):
            w(ctx, sp, 2)
            call("SetMonData", wild + 72 * i, md["MON_DATA_SPECIES"], ctx)
        if preset:
            w(ctx, preset, 2)
            call("SetMonData", wild, md["MON_DATA_HELD_ITEM"], ctx)
        w("gBattleTypeFlags", battle)
        w(room_type, area, 1)
        call("SeedRng", 123)
        call("SetWildMonHeldItem")
        items = tuple(get(wild + 72 * i, "HELD_ITEM") for i in range(6))
        assert items == expected + (0,) * (6 - len(expected)), (battle, species, items)
        assert r("gRngValue") == rng_after[draws], (battle, species, draws)

    pair = (446, 151)
    roll(0, pair, (483, 0), 1)  # Single, next slot already contains a mon.
    roll(1, pair, (483, 533), 2)
    roll(1, (446,), (483, 0), 1)  # No second opponent.
    roll(1, pair, (91, 533), 1, preset=91)  # Leave a scripted Ability Patch alone.
    roll(1, pair, (0, 0), 2, area=6)  # Wild Den filters both items.
    roll(9, pair, (0, 0), 0)  # Trainer doubles never roll wild items.
    U.mem_write(wild, saved)
    w("gBattleTypeFlags", flags)
    w(room_type, room, 1)
    w("gRngValue", seed)


check_wild_items()
passed("Wild held items stay in their own slots, respect room rules and skip empty or preset slots")


# Execute the actual capture script commands and the shared run-exit routine.
# Start each route in a clean emulated save. This never touches a real save.
def check_catch_route(route, active, outcome, badges):
    call("SaveBlockRogue_ClearData")
    call("ClearSaveBlockWorld")
    call("ClearSaveBlockPlayer")
    call("InitSavePointers")
    call("UpdateBagItemsPointers")
    call("RogueSafari_ResetSpawns")
    U.mem_write(addr("gRogueRun"), bytes(syms["gRogueRun"][1]))
    U.mem_write(mon, bytes(72 * 6))
    w("gPlayerPartyCount", 0, 1)
    call("SaveBlockRogue_SaveHubStates")
    call("FlagSet", 0x20)
    call("Rogue_SetCurrentDifficulty", badges)
    wild = addr("gEnemyParty")
    call("RogueGift_CreateWithTraits", id, traits, wild, 6, 50, 31)
    if active:
        assert call("UnlockMonInnate", wild, 270)
    # Deliberately differ from the permanent tutor moves and stat mask.
    # Equipped moves are temporary. Exact custom stat overrides persist.
    for slot, move in enumerate((53, 89, 851, 848)):
        call("SetMonMoveSlot", wild, move, slot)
    # Distinct values expose swapped fields and unintended rerolls.
    for field, value in [("NATURE", 17), ("MARKINGS", 11), ("TERA_TYPE", 7),
                         ("GIGANTAMAX_FACTOR", 1), ("IS_SHINY", 1), ("HP_IV", 19),
                         ("SPDEF_IV", 27), ("POKEBALL", 3), ("MET_LEVEL", 10),
                         ("CUSTOM_SPATK", 6), ("HP_EV", 171), ("SPEED_EV", 127),
                         ("PP_BONUSES", 228), ("FRIENDSHIP", 233)]:
        w(0x3006100, value)
        call("SetMonData", wild, md["MON_DATA_" + field], 0x3006100)
    U.mem_write(0x3006100, bytes(range(187, 197)) + b"\xff")
    call("SetMonData", wild, md["MON_DATA_NICKNAME"], 0x3006100)
    def identity(p):
        check(p, active)
        call("GetMonData", p, md["MON_DATA_NICKNAME"], 0x3006100)
        return (mem(0x3006100, 10), mem(p + 20, 4), *[get(p, key) for key in
            ("PERSONALITY", "IVS", "NATURE", "MARKINGS", "TERA_TYPE",
             "GIGANTAMAX_FACTOR", "GENDER_FLAG", "IS_SHINY", "ABILITY_NUM", "POKEBALL",
             "CUSTOM_SPATK",
             "HP_EV", "SPEED_EV", "FRIENDSHIP", "MET_LEVEL")])
    def moves(p):
        return tuple(get(p, key) for key in ("MOVE1", "MOVE2", "MOVE3", "MOVE4", "PP_BONUSES"))

    def check_restored(p):
        assert identity(p) == before, (route, before, identity(p))
        equipped = moves(p)
        assert equipped[:3] == (57, 85, 33) and equipped[4] == 0, (route, equipped)
        assert equipped[3] not in run_moves[:4] + equipped[:3], (route, equipped)

    before = identity(wild)
    run_moves = moves(wild)
    w("gBattlersCount", 2, 1)
    U.mem_write(addr("gBattlerPositions"), bytes(range(4)))
    U.mem_write(addr("gBattlerPartyIndexes"), bytes(8))
    w(addr("gBattleMons") + 96 + 42, 1, 2)
    assert call("GetCatchingBattler") == 1
    def dispatch(discard):
        U.mem_write(0x3006150, bytes([0, discard]))
        w("gBattlescriptCurrInstr", 0x3006150)
        call("Cmd_rogue_caughtmon")
    dispatch(False)
    assert identity(wild) == before and moves(wild) == run_moves
    if route == "discard":
        dispatch(True)
        assert not r("gPlayerPartyCount", 1)
    else:
        call("Cmd_givecaughtmon")
        assert r("gPlayerPartyCount", 1) == 1 and identity(mon) == before, (route, r("gPlayerPartyCount",1), before, identity(mon))
        assert moves(mon) == run_moves
        if route in ("release", "replace"):
            # Fill the empty slot the way the catch script does after a replacement.
            call("RemoveMonAtSlot", 0, 1, int(route == "release"))
            assert get(mon, "SPECIES") == 0
            if route == "replace":
                call("CreateMon", wild, 144, 50, 31, 1, 123, 0, 0)
                call("Cmd_givecaughtmon")
                assert get(mon, "SPECIES") == 144
        if route == "daycare":
            call("Rogue_SwapMonInDaycare", mon, 2)
            call("CalculatePlayerPartyCount")
        if route in ("loss", "fainted", "kept"):
            w(addr("gPlayerParty") + 62, 0, 2)
        if route in ("fainted", "kept"):
            call("Rogue_SetConfigToggle", 8, 1)
            call(option_helpers["SetMenuItemValue"], keep_opt, int(route == "kept"))
            call("RemoveAnyFaintedMons", 0)
            assert r("gPlayerPartyCount", 1) == int(has_cheats and route == "kept")
    w("gBattleOutcome", outcome, 1)
    call("Rogue_EndRun")
    assert not call("Rogue_IsRunActive")
    assert not r("gPlayerPartyCount", 1)
    # Serialize, erase the RAM image, reload, then compare preview and real encounter.
    call("SaveBlockRogue_FormatForWriting")
    raw = mem("gSaveBlockRogue", syms["gSaveBlockRogue"][1])
    world = mem("gSaveBlockWorld", syms["gSaveBlockWorld"][1])
    call("SaveBlockRogue_ClearData")
    call("ClearSaveBlockWorld")
    U.mem_write(addr("gSaveBlockWorld"), world)
    U.mem_write(addr("gSaveBlockRogue"), raw)
    assert call("SaveBlockRogue_FormatForReading")
    entries = [i for i in range(85) if r(rb + 528 + i * 32, 2) & 2047]
    if route == "replace":
        assert entries == [0, 60] and r(rb + 528 + 60 * 32, 2) & 2047 == 144
    else:
        assert len(entries) == 1, (route, entries)
    idx = entries[0]
    assert r(rb + 528 + idx * 32 + 18, 1) == (42 if route in ("discard", "release", "replace") else 58)
    call("RogueSafari_CreatePreview", preview, idx)
    assert get(preview, "SPECIES") == 4
    check_restored(preview)
    call("FlagSet", 0x21)
    call("RogueSafari_EnqueueBattleMonByIndex", idx)
    call("CreateMon", wild, 4, 5, 31, 0, 0, 0, 0)
    call("Rogue_ModifyWildMon", wild)
    check_restored(wild)
    w("gBattleOutcome", 4, 1)  # fleeing must leave the record available
    call("Rogue_Safari_EndWildBattle")
    assert r(rb + 528 + idx * 32, 2) & 2047
    U.mem_write(mon, bytes(72 * 6))
    call("Cmd_givecaughtmon")
    w("gBattleOutcome", 7, 1)
    call("Rogue_Safari_EndWildBattle")
    assert not (r(rb + 528 + idx * 32, 2) & 2047)
    check_restored(mon)
    passed("Capture through Safari recapture:", route, "active", active)  # SAFARI_RETENTION SAFARI_RECONSTRUCTION


for path, result, badges in [("discard", 9, 0), ("release", 9, 3), ("replace", 9, 3),
                             ("win", 1, 14), ("loss", 2, 3),
                             ("forfeit", 9, 4), ("daycare", 9, 2), ("fainted", 1, 3), ("kept", 2, 3)]:
    for active in (0, 1):
        check_catch_route(path, active, result, badges)

# Custom IDs used to share 25 lookup slots. Storing the 26th catch could
# delete an earlier one while the ordinary Safari group was still half empty.
call("SaveBlockRogue_ClearData")
call("RogueSafari_ResetSpawns")
wild_slot = addr("gEnemyParty")
ids = []
for slot in range(60):
    gift = (id & ~1023) | (slot + 1)
    ids.append(gift)
    call("RogueGift_CreateWithTraits", gift, traits, wild_slot, 6, 50, 31)
    call("RogueSafari_PushBoxMon", wild_slot)
for slot in (37, 5):
    call("RogueSafari_ClearSafariMonAtIdx", slot)
    del ids[slot]
call("RogueSafari_CompactEmptyEntries")
for slot, gift in enumerate(ids):
    call("RogueSafari_CreatePreview", preview, slot)
    assert get(preview, "OT_ID") == gift
    assert get(preview, "CUSTOM_ABILITY") == 311 and get(preview, "INNATE_ID") == 270
passed("60 custom catches, two removals and Safari compaction")  # SAFARI_RECONSTRUCTION SAFARI_SELECTION UNIQUE_IDENTITY

# Compare the release ROM's award to Rogue's own linear scale. At the boss
# cap, Overlevel grants 34% of one 300-point step, irrespective of vanilla EXP.
call("SaveBlockRogue_ClearData")
call("ClearSaveBlockWorld")
call("InitSavePointers")
w("gBattleTypeFlags", 0)
U.mem_write(addr("gRogueRun"), bytes(syms["gRogueRun"][1]))
gain = 0x3006100
for level in (1, 5, 50, 99, 100):
    for growth in range(6):
        assert call("Rogue_ModifyExperienceTables", growth, level) == level * 300
for badges in (0, 4, 8):
    call("FlagSet", 0x20)
    call("Rogue_SetCurrentDifficulty", badges)
    target = call("Rogue_CalculatePlayerMonLvl")
    cap = call("Rogue_CalculateBossMonLvl")
    assert 2 < target <= cap < 100
    for level, over, expected in ((2, 0, (target - 2) * 300), (cap, 0, 0), (cap, 1, 102)):
        call("Rogue_SetConfigToggle", 1, over)  # CONFIG_TOGGLE_OVER_LVL
        call("RogueGift_CreateWithTraits", id, traits, wild_slot, 6, level, 31)
        w(gain, 1234)  # sentinel for a mainline award that must be replaced
        call("Rogue_ModifyExpGained", wild_slot, gain)
        assert r(gain) == expected, (level, over, target, cap, r(gain))
    call("FlagClear", 0x20)
    w(gain, 1234)
    call("Rogue_ModifyExpGained", wild_slot, gain)
    assert r(gain) == 0
passed("Rogue EXP scale, catch-up, boss cap, Overlevel and hub at badges 0, 4 and 8")

# Drive the summary input handler, preview copy and B callback. Skip drawing,
# sound and sprite cleanup. The Safari list is deliberately sparse and every  # SAFARI_SELECTION
# entry in a group has the same species, but a different custom gift ID.
def stub_ui(uc, pc, size, data):
    uc.reg_write(UC_ARM_REG_R0, 0)
    uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))


for name in ("StopPokemonAnimations", "BeginNormalPaletteFade", "MenuHelpers_ShouldWaitForLinkRecv",
             "ResetSpriteData", "FreeAllSpritePalettes", "FreeAllWindowBuffers",
             "StopCryAndClearCrySongs", "m4aMPlayVolumeControl", "GetLRKeysPressed"):
    U.hook_add(UC_HOOK_CODE, stub_ui, begin=addr(name), end=addr(name))
# Other interface modules have identically named static handlers.
handler, = [p for p in input_handlers
            if addr("CloseSummaryScreen") < p < addr("ChangeSummaryPokemon")]
request = addr("sPokedexViewReq") + 4  # perView.selectMon
entries = rb + 528
call("InitHeap", addr("gHeap"), 0x1C000)
w("gMonSpritesGfxPtr", 0x02010000)  # display graphics are not used in this test
w("gPaletteFade", 0, 4)
w(addr("gPaletteFade") + 4, 0, 4)
call("RogueSafari_ResetSpawns")
U.mem_write(entries, bytes(85 * 32))
regular = [i for i in range(60) if i not in (0, 5, 18, 33)]
legend = [60, 67, 83, 84]
for slot in regular + legend:
    gift = (id & ~1023) | (slot + 1)
    call("RogueGift_CreateWithTraits", gift, traits, wild_slot, 646 if slot >= 60 else 6, 50, 31)
    call("RogueSafari_CopyToSafariMon", wild_slot, entries + slot * 32)
saved_entries = mem(entries, 85 * 32)
parties = mem(mon, 432), mem(wild_slot, 432)
rng = ("gRngValue", "gRng2Value", "gRngRogueValue")


def browse(slots, start, scroll, steps, expected_scroll):
    index = start
    U.mem_write(request + 2, bytes((1, scroll, start - 7 * scroll, slots[start])))
    call("ShowSafariSummary", slots[start], addr("CB2_ReturnFromSafariSummary") | 1)
    screen = r("sMonSummaryScreen")
    assert screen
    current = screen + 12  # the only expanded Pokemon on this screen
    random_state = tuple(r(key) for key in rng)
    for step in [0] + steps:
        if step:
            w(addr("gMain") + 0x2E, 0x80 if step > 0 else 0x40, 2)
            w("gTasks", handler | 1)
            call(handler, 0)
            changed = 0 <= index + step < len(slots)
            assert r("gTasks") == ((addr("Task_ChangeSummaryMon") if changed else handler) | 1)
            if changed:
                index += step
        call("CopyMonToSummaryStruct", current)
        assert get(current, "OT_ID") == (id & ~1023) | (slots[index] + 1)
        assert tuple(r(key) for key in rng) == random_state
    w(addr("gMain") + 0x2E, 2, 2)  # B
    call(handler, 0)
    assert r("gTasks") == addr("CloseSummaryScreen") | 1
    call("CloseSummaryScreen", 0)
    assert r("gLastViewedMonIndex", 1) == slots[index]
    call("CB2_ReturnFromSafariSummary")
    scroll, cursor, slot = mem(request + 3, 3)
    assert scroll == expected_scroll and cursor < 28 and scroll * 7 + cursor == index
    assert slot == slots[index]
    # Battle and Release resolve the visible index through this same helper.
    assert call("SafariSlotAt", call("RoguePokedex_GetDexVariant"), index) == slot
    assert mem(entries, 85 * 32) == saved_entries
    assert (mem(mon, 432), mem(wild_slot, 432)) == parties
    assert call("RogueSafari_GetPendingBattleMon") == 0


browse(regular, 0, 0, [-1] + [1] * len(regular), 4)
browse(regular, 55, 4, [-1] * 56, 0)
browse(regular, 30, 2, [1, -1, 1], 2)
browse(legend, 0, 0, [-1, 1, 1, 1, 1], 0)
browse(legend, 3, 0, [-1, -1, -1, -1], 0)
passed("Safari Up, Down and B across both lists, holes, duplicates, rows, boundaries and unchanged party/RNG")  # SAFARI_RETENTION SAFARI_SELECTION

# Exercise the compiled run generator with no imported save or menu input.
# A missing Official slot (formerly Sinnoh Elite 2) used to spin in the
# selection loop. The ARM instruction limit also catches that failure.
def trainer_roles(index):
    assert 1 <= index <= 329, index  # neither TRAINER_NONE nor a debug dummy
    return struct.unpack("<II", mem(addr("gRogueTrainers") + index * 56 + 8, 8))


def check_fresh_trainers():
    run = addr("gRogueRun")
    for mode in range(6):  # Standard, Rainbow, Official, both Gauntlets, Fast Path
        call("Rogue_SetConfigRange", 5, mode)
        for region in range(9, 20):  # Rogue alone, each region, all together
            for i in range(9, 19):
                call("Rogue_SetConfigToggle", i, int(i == region or region == 19))
            # Known rematches at Galar gym 8 / Elite 1 and on pool
            # exhaustion in Kanto Rainbow. Reuse those seeds on both builds.
            seed = {(0, 17): 2, (2, 17): 4, (1, 10): 7, (0, 16): 16}.get(
                (mode, region), 0x1234 + region)
            w("gRngRogueValue", seed)
            w("gRngValue", seed)
            call("Rogue_ChooseRivalTrainerForNewAdventure")
            call("Rogue_ChooseBossTrainersForNewAdventure")
            bosses = struct.unpack("<14H", mem(run + 844, 28))
            assert bosses[-1] == r(run + 1110, 2)
            assert all(a != b for a, b in zip(bosses, bosses[1:])), (mode, region, bosses)
            for position, trainer in enumerate(bosses):
                classes, flags = trainer_roles(trainer)
                assert flags & (2 if position == 13 else 1), (mode, region, position, trainer)
                if 10 <= region <= 18:
                    assert flags & (1 << (region - 4)), (mode, region, position, trainer)
                if position < 13 and mode in (0, 2, 3, 5):
                    category = 0xff if position < 8 else 0xf00 if position < 12 else 0x1000
                    assert classes & category, (mode, region, position, trainer)
                    if mode == 2:
                        assert classes & (1 << position), (region, position, trainer)
            if region == 10 and mode in (0, 2, 3, 5):
                assert set(bosses[:8]) == set(range(6, 14))
                assert set(bosses[8:12]) == {2, 3, 4, 5}  # Lance belongs here
    # Kanto and Johto both use Rocket. Flare skips the reserved Neo Plasma bit.
    call("Rogue_SetConfigRange", 5, 0)
    for team, group in enumerate((1, 1, 2, 4, 8, 16, 64)):
        w(run + 1114, team, 2)
        call("Rogue_ChooseTeamBossTrainerForNewAdventure")
        classes, flags = trainer_roles(r(run + 1112, 2))
        assert flags & 16 and classes & group
        for kind, role in (("Spectator", 4), ("Route", 4), ("TeamHideout", 8)):
            call("Rogue_Choose" + kind + "Trainers", 0x03007000, 19)
            for trainer in struct.unpack("<19H", mem(0x03007000, 38)):
                classes, flags = trainer_roles(trainer)
                assert flags & role
                allowed = {"Spectator": (0,), "Route": (0, group), "TeamHideout": (group,)}
                assert classes & 0x5F in allowed[kind], (kind, team, trainer)


call("SaveBlockRogue_ClearData")
call("FlagClear", 0x20)
check_fresh_trainers()
passed("66 fresh schedules across six modes, plus spectators, routes and hideouts")  # TRAINER_ID_STABILITY


# Kleen | Drive the cauldron's real input and bag code. Stub only its window
# and drawing calls, using the existing sound and tilemap hooks above.
def check_cauldron():
    for fn in ("AddWindow", "RemoveWindow", "SetStandardWindowBorderStyle", "DrawPotionBatch"):
        U.hook_add(UC_HOOK_CODE, stub_ui, begin=addr(fn), end=addr(fn))
    U.ctl_flush_tb()
    call("InitHeap", addr("gHeap"), 0x1C000)
    oran, potion = 531, 39
    up, down, left, right, ok, back = 64, 128, 32, 16, 1, 2
    recipe, quantity, window, available = ("gSpecialVar_0x800" + str(i) for i in range(4, 8))

    def bag():
        return mem(r("gSaveBlockWorldPtr"), syms["gSaveBlockWorld"][1]), mem("gBagPockets", syms["gBagPockets"][1])

    def stock(berries, *, full=False, partial=False):
        call("ClearBag")
        while berries:
            stack = min(999, berries)
            assert call("AddBagItem", oran, stack)
            berries -= stack
        if partial:
            for _ in range(2):
                assert call("AddBagItem", potion, 999)
            pocket = addr("gBagPockets") + 8 * (call("ItemId_GetPocket", potion) - 1)
            for i in range(2):
                call("SetBagItemQuantity", r(pocket) + 4 * i + 2, 997)
        if full:
            for _ in range(call("GetBagUnreservedFreeSlots")):
                assert call("AddBagItem", 1, 999)  # Poké Balls in another pocket
            assert not call("GetBagUnreservedFreeSlots")

    def press(key, expected):
        w(addr("gMain") + 0x2E, key, 2)
        w(addr("gMain") + 0x30, key, 2)
        assert call("ScriptMenu_ChoosePotionBatch") == (key in (ok, back))
        assert r(quantity, 2) == expected and r("gSpecialVar_Result", 2) == (key == ok)
        assert r(window, 2) == (255 if key in (ok, back) else 0)

    def prepare(item, enough=True):
        w(recipe, item, 2)
        call("ScriptMenu_PreparePotionBatch")
        assert r(available, 2) == call("GetItemCountInBag", oran)
        assert r("gSpecialVar_Result", 2) == enough and not r(quantity, 2)
        if enough:
            press(0, 1)

    def brew(success, remaining, produced):
        before = bag()
        call("ScriptMenu_BrewPotionBatch")
        assert r("gSpecialVar_Result", 2) == success and not r(quantity, 2)
        assert call("GetItemCountInBag", oran) == remaining
        assert call("GetItemCountInBag", r(recipe, 2)) == produced
        if not success:
            assert bag() == before  # Check every stack, order and restored pocket pointers.

    stock(0)
    prepare(potion, False)
    for item, cost in enumerate((2, 5, 20, 40), potion):
        stock(cost - 1)
        prepare(item, False)
        stock(14 * cost + 1)
        before = bag()
        prepare(item)
        for key, amount in ((left, 1), (right, 11), (right, 14), (up, 1),
                            (down, 14), (left, 4), (down, 3), (up, 4), (back, 0)):
            press(key, amount)
        assert bag() == before
        prepare(item)
        press(down, 14)
        press(ok, 14)
        assert bag() == before
        brew(True, 1, 14)
    passed("Cauldron recipes, insufficient berries, D-pad limits, cancel and confirm")

    for berries, limit in ((999, 499), (2001, 999)):
        stock(berries)
        prepare(potion)
        press(down, limit)
        press(ok, limit)
        brew(True, berries - 2 * limit, limit)
    stock(6)
    prepare(potion)
    press(down, 3)
    press(ok, 3)
    assert call("RemoveBagItem", oran, 1)
    brew(False, 5, 0)
    passed("Cauldron handles 999 Orans, several stacks, the batch cap and stale confirmation")

    for berries, partial, amount, success in ((5, False, 2, False), (4, False, 2, True),
                                               (11, True, 5, False), (9, True, 4, True)):
        stock(berries, full=True, partial=partial)
        prepare(potion)
        press(down, amount)
        press(ok, amount)
        added = amount if success else 0
        brew(success, berries - 2 * added, (1994 if partial else 0) + added)
        assert not call("GetBagUnreservedFreeSlots")
    passed("Cauldron rolls back full bags, reuses the last berry slot and fills partial stacks")


check_cauldron()
