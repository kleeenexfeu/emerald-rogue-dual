"""Kleen 2.1 regression tests, run from source after building the release ROM."""
import math
from pathlib import Path
from rogue_test_report import passed  # BUILD_WORKFLOW

exec(Path("tools/test_dual_abilities.py").read_text().split("def innate(")[0])

# Some private helpers have duplicate names in the Rogue difficulty menu.
nm_lines = run(["arm-none-eabi-nm", "-S", "emeraldrogue.elf"]).splitlines()
for name in ("GetMenuItemValue", "SetMenuItemValue"):
    sym[name] = min(
        (int(line.split()[0], 16) for line in nm_lines if line.endswith(" " + name)),
        key=lambda address: abs(address - sym["OnOff_DrawChoices"]),
    )
game_menu = Path("src/option_menu.c").read_text().split("// Menu items", 1)[1]
opt = re.findall(r"^    (MENUITEM_\w+),", game_menu, re.M).index("MENUITEM_ALWAYS_CATCH")
marks = re.findall(r"^    (MON_DATA_\w+),", Path("include/pokemon.h").read_text(), re.M).index("MON_DATA_MARKINGS")


def stub(name, callback=lambda: 0):
    def intercept(cpu, pc, size, user):
        cpu.reg_write(UC_ARM_REG_R0, callback())
        cpu.reg_write(UC_ARM_REG_PC, cpu.reg_read(UC_ARM_REG_LR))

    U.hook_add(UC_HOOK_CODE, intercept, begin=sym[name], end=sym[name])


# Skip drawing and sound, keeping the menu input and PC writeback in ARM.
for name in ("CreateMonMarkingsMenuSprites", "PlaySE", "FreeMonMarkingsMenu",
             "ClearStdWindowAndFrameToTransparent", "ScheduleBgCopyTilemapToVram",
             "LoadDisplayMonGfx", "PrintDisplayMonInfo", "UpdateWaveformAnimation"):
    stub(name)
for line in nm_lines:
    if line.endswith(" PrintMessage"):
        sym["skip_print"] = int(line.split()[0], 16)
        stub("skip_print")
init()
storage = 0x2018000
w("sStorage", storage, 4)
# Storage.markMenu and displayMonMarkings offsets in this release.  # PC_MARKING_BITS
call("InitMonMarkingsMenu", storage + 0xDC4)
w("gSaveBlockPc", 14)
w("sCursorPosition", 29)
box = call("GetBoxedMonPtr", 14, 29)
w(0x3006000, S("CHARMANDER"), 2)
call("SetBoxMonData", box, 8, 0x3006000)


def press(key):
    w("gMain", key, 2, 0x2E)
    call("Task_ShowMarkMenu", 0)
    w("gMain", 0, 2, 0x2E)


def choose(*keys):
    for key in (0, *keys):
        press(key)
    assert r(storage) == 0


a, b, down, up = 1, 2, 128, 64
choose(a, down, down, a, down, down, a)
assert call("GetCurrentBoxMonData", 29, marks) == 5
choose(a, b)
assert call("GetCurrentBoxMonData", 29, marks) == 5
choose(a, up, a)
assert call("GetCurrentBoxMonData", 29, marks) == 5
choose(a, down, down, down, down, a)
assert call("GetCurrentBoxMonData", 29, marks) == 4
w("sCursorArea", 1)
w("sCursorPosition", 0)
w(storage + 0xD0B, 0)
choose(down, a, down, down, down, a)
assert call("GetMonData", sym["gPlayerParty"], marks, 0) == 2
assert call("GetCurrentBoxMonData", 29, marks) == 4
passed("PC Mark menu, OK, B, Cancel, party and final box slot.")  # PC_MARKING_BITS

# Keep the real Enigma Berry distinct from the obsolete event placeholder.  # BAG_POKEBLOCKS
assert call("ItemId_GetHoldEffect", 585) == 97
assert call("GetItemIconPicOrPalette", 585, 0) != call("GetItemIconPicOrPalette", 0, 0)
for item in (592, 708, 711, 712, 713, 733):
    assert not call("Rogue_IsItemEnabled", item)
    for which in (0, 1):
        assert call("GetItemIconPicOrPalette", item, which) == call("GetItemIconPicOrPalette", 0, which)
assert call("GetFlavorRelationByPersonality", 1, 0) == 1
assert call("GetFlavorRelationByPersonality", 1, 4) & 255 == 255
passed("Retired items and nature preferences.")  # BAG_POKEBLOCKS RETIRED_SYSTEMS

# Control the RNG and skip animations. Use the real capture command and options.
stub("Sqrt", lambda: math.isqrt(U.reg_read(UC_ARM_REG_R0)))
stub("Random", lambda: roll)
stub("BtlController_EmitBallThrowAnim")
stub("MarkBattlerForControllerExec")
stub("TryBattleFormChange")
U.ctl_flush_tb()
init()
w("gBattleSpritesDataPtr", 0x2018000, 4)
w(0x2018008, 0x2018100, 4)
mon(1, "KYUREM", "PRESSURE")
call("SetDefaultOptions")
has_cheats = "sText_Cheats" in sym
assert call("GetMenuItemValue", opt) == has_cheats


def throw(enabled, ball, expected, flags=0):
    call("SetMenuItemValue", opt, enabled)
    assert call("GetMenuItemValue", opt) == (enabled and has_cheats)
    w("gBattleTypeFlags", flags, 4)
    w("gLastUsedItem", ball, 2)
    w("gBattlescriptCurrInstr", 0, 4)
    call("Cmd_handleballthrow")
    assert r("gBattlescriptCurrInstr", 4) == sym["BattleScript_" + expected], expected


roll = 65535
throw(0, 1, "ShakeBallThrow")
throw(1, 1, "SuccessBallThrow" if has_cheats else "ShakeBallThrow")
throw(0, 4, "SuccessBallThrow")
throw(1, 1, "TrainerBallBlock", 1 << 3)
throw(1, 1, "WallyBallThrow", 1 << 9)
throw(0, 1, "ShakeBallThrow")
call("FlagSet", 0x21)  # FLAG_ROGUE_WILD_SAFARI
throw(0, 1, "SuccessBallThrow")
call("FlagClear", 0x21)
roll = 0
throw(0, 1, "SuccessBallThrow")
passed("Build-specific catch rules, normal success/failure, Master Ball, trainer, tutorial and Safari.")  # GUARANTEED_CATCH

# Exercise summary extraction and the strings passed to the actual text printer.
init()
call("SetDefaultFontsPointer")
screen = 0x2018000
current = screen + 12
w("sMonSummaryScreen", screen, 4)
profile = r("gSaveBlockPlayerPtr", 4)
player_name = bytes(range(187, 194))
U.mem_write(profile, player_name + b"\xff")
w(profile + 10, 123, 4)
printed = []


def text_at(address):
    return bytes(U.mem_read(address, 32)).split(b"\xff", 1)[0]


def capture_text():
    address = r(U.reg_read(UC_ARM_REG_SP) + 16, 4)
    printed.append(text_at(address))
    return 0


stub("AddTextPrinterParameterized4", capture_text)
stub("AddWindow")
U.ctl_flush_tb()
for rarity in (None, 0, 1, 2):
    U.mem_write(screen, bytes(0x6000))
    if rarity is None:
        call("CreateMon", current, 6, 50, 31, 1, 42, 1, 123)
    else:
        # Keep identical move IDs. The saved rarity must choose the label.
        call("RogueGift_CreateWithTraits", 0xC0000021, rarity << 27, current, 6, 50, 31)
    for frame in range(5):
        assert call("ExtractMonDataToSummaryStruct", current) == (frame == 4)
    printed.clear()
    call("PrintMonOTName")
    call("PrintMonOTID")
    if rarity is None:
        assert player_name in printed and call("DoesMonOTMatchOwner")
    else:
        assert text_at(call("RogueGift_GetRarityName", rarity)) in printed, printed
        assert player_name not in printed
passed("Player name and saved Unique rarity labels in the summary.")  # TRAINER_NAME_STORAGE

# These use the actual menu write path and difficulty presets. The party is
# synthetic, so no adventure, quest or inventory rewards are needed here.
keep = re.findall(r"^    (MENUITEM_\w+),", game_menu, re.M).index("MENUITEM_KEEP_FAINTED")
fields = re.findall(r"^\s*(MON_DATA_\w+),", Path("include/pokemon.h").read_text(), re.M)
first = sym["gPlayerParty"]
second = first + 72

def party_stat(mon_ptr, field):
    return call("GetMonData", mon_ptr, fields.index("MON_DATA_" + field), 0)

def change_hp(mon_ptr, value):
    w(0x3006000, value, 2)
    call("SetMonData", mon_ptr, fields.index("MON_DATA_HP"), 0x3006000)

for difficulty in (2, 3):
    init()
    call("SetDefaultOptions")
    assert call("GetMenuItemValue", keep) == has_cheats
    assert not call("Rogue_ShouldReleaseFaintedMons")
    call("SetMenuItemValue", keep, 0)
    call("Rogue_SetDifficultyPreset", difficulty)
    assert call("Rogue_ShouldReleaseFaintedMons")
    call("CreateMon", first, S("CHARMANDER"), 50, 31, 1, 42, 1, 123)
    call("CreateMon", second, S("SQUIRTLE"), 50, 31, 1, 42, 1, 123)
    change_hp(first, 0)
    change_hp(second, 1)
    call("Rogue_HealAlivePlayerParty")
    assert party_stat(first, "HP") == 0
    assert party_stat(second, "HP") == party_stat(second, "MAX_HP") > 1
    call("SetMenuItemValue", keep, 1)
    call("SetMenuItemValue", opt, 1)
    assert call("GetMenuItemValue", keep) == has_cheats
    assert call("GetMenuItemValue", opt) == has_cheats
    call("Rogue_HealAlivePlayerParty")
    assert party_stat(first, "HP") == (party_stat(first, "MAX_HP") if has_cheats else 0)
    assert call("Rogue_GetDifficultyPreset") == difficulty
    assert call("Rogue_GetDifficultyRewardLevel") == difficulty
    assert call("Rogue_ShouldReleaseFaintedMons")
    change_hp(first, 0)
    call("RemoveAnyFaintedMons", 0)
    if has_cheats:
        assert party_stat(first, "SPECIES") == S("CHARMANDER") and party_stat(first, "HP") == 0
        call("SetMenuItemValue", keep, 0)
        assert call("GetMenuItemValue", opt)
        call("RemoveAnyFaintedMons", 0)
    assert party_stat(first, "SPECIES") == S("SQUIRTLE") and not party_stat(second, "SPECIES")
passed("Hard and Brutal keep their presets and reward levels. Release, keep and healing.")  # KEEP_FAINTED_RULES

# Verify the compiled dispatcher, since removing a C file can otherwise leave
# a script special pointing at the retired fallback without a linker failure.
exports = {name: int(a, 16) for a, name in re.findall(
    r"^([0-9a-f]+) T (\w+)$", run(["arm-none-eabi-nm", "emeraldrogue.elf"]), re.M)}
for name in ("BufferMonNickname", "ChangePlayerNickname", "ChangePokemonHubName",
             "ChangePokemonNickname", "ChangeBoxPokemonNickname"):
    ptr = r(sym["gSpecials"] + 4 * sym["SPECIAL_" + name], 4)
    assert ptr == (exports[name] | 1), name
assert "ChangePokemonNicknameFromPartyMenu" in exports
assert "HomePerStepCallback" in sym
passed("Hub, player, party and PC naming callbacks remain connected.")  # TRAINER_NAME_STORAGE
