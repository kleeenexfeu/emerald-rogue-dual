"""Follow TM and battle move-selection callbacks in the linked ARM game."""
from pathlib import Path
exec(Path("tools/test_dual_abilities.py").read_text().split("def innate(")[0])

# Kleen | Keep allocation, selection, text, page switching, return and teaching
# in the ROM. Only substitute BIOS transfers, graphics, fades and sounds.
for start, size in ((0x5000000, 0x1000), (0x6000000, 0x20000), (0x7000000, 0x1000)):
    U.mem_map(start, size)


def callback(name):
    return sym[name] | 1


def transfer(uc, pc, size, name):
    src, dst, mode = [uc.reg_read(UC_ARM_REG_R0 + i) for i in range(3)]
    result = 0
    if name in ("CpuSet", "CpuFastSet"):
        unit = 4 if name == "CpuFastSet" or mode & 0x4000000 else 2
        n = mode & 0x1FFFFF
        repeat = n if mode & 0x1000000 else 1
        data = bytes(uc.mem_read(src, unit if repeat == n else n * unit))
        uc.mem_write(dst, data * repeat)
    elif name == "RequestDma3Copy":
        # Kleen | This callback-only fixture has no VBlank DMA worker.
        # Complete real transfers synchronously so the optional Summary
        # paint map reaches VRAM before the next decompression check.
        uc.mem_write(dst, bytes(uc.mem_read(src, mode & 0xFFFF)))
    elif name in ("PutWindowTilemap", "ClearWindowTilemap"):
        assert src < 32, (name, src, hex(uc.reg_read(UC_ARM_REG_LR)))
        return
    elif name == "IsFanfareTaskInactive":
        result = 1
    uc.reg_write(UC_ARM_REG_R0, result)
    uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))


sym["PrintMessage"] = min(
    (int(line.split()[0], 16) for line in symbols if line.endswith(" PrintMessage")),
    key=lambda address: abs(address - sym["ItemUseCB_TMHM"]),
)
for name in (
    "CpuSet CpuFastSet RequestDma3Copy ClearWindowTilemap PutWindowTilemap CopyWindowToVram "
    "CopyWindowRectToVram PlaySE PlayFanfare BeginNormalPaletteFade "
    "IsFanfareTaskInactive StopCryAndClearCrySongs m4aMPlayVolumeControl "
    "RunTextPrintersRetIsActive PrintMessage CreateYesNoMenu EraseYesNoWindow "
    "HandleBattleWindow BattlePutTextOnWindow BattleCreateYesNoCursorAt "
    "BeginHardwarePaletteFade FillAroundBattleWindows UpdateMonDisplayInfoAfterRareCandy PlayFanfareByFanfareNum "
    "ResetVramOamAndBgCntRegs DecompressAndCopyTileDataToVram LZ77UnCompWram LZ77UnCompVram "
).split():
    U.hook_add(UC_HOOK_CODE, transfer, name, begin=sym[name], end=sym[name])

A_KEY, B_KEY, RIGHT, LEFT, UP, DOWN = 1, 2, 16, 32, 64, 128
PARTY = sym["gPlayerParty"]
TARGET = PARTY + 72
RIGHT_MON = sym["gBattleMons"] + 2 * 96
BASE = [M(move) for move in ("SCRATCH", "GROWL", "EMBER", "DRAGON_CLAW")]
HEAP, CAPACITY = 0x2008000, 0x14000
SCRIPT = 0x2007A00


def setup(single, battle=False):
    init()
    for block in ("gSaveBlockWorld", "gSaveBlockPlayer"):
        w(block + "Ptr", sym[block], 4)
    call("SaveBlockRogue_UpdatePointers")
    call("InitHeap", HEAP, CAPACITY)
    call("ResetTasks")
    call("SetDefaultFontsPointer")
    call("CreateMon", PARTY, S("PIKACHU"), 55, 31, 1, 987, 1, 0)
    call("CreateMon", TARGET, S("CHARIZARD"), 63, 31, 1, 123, 1, 0)
    for i, move in enumerate(BASE):
        call("SetMonMoveSlot", TARGET, move, i)
    w(SCRIPT, 255)
    call("SetMonData", TARGET, 18, SCRIPT)  # 3 PP Ups in each slot
    assert call("UnlockMonInnate", TARGET, call("GetSpeciesInnate", S("CHARIZARD")))
    w("gPlayerPartyCount", 2)
    w("gSaveBlockPlayer", 128 if single else 0, 4, 3272)
    if battle:
        w("gMain", 2, 1, 0x439)
        w("gBattleTypeFlags", 1, 4)
        w("gBattlersCount", 4)
        w("gBattlerPartyIndexes", 1, 2, 4)
        w(r("gBattleStruct", 4) + 34, 1)
        w("gBattlescriptCurrInstr", SCRIPT, 4)
        mon(2, "CHARIZARD", "BLAZE")
        for i, move in enumerate(BASE):
            call("SetBattleMonMoveSlot", RIGHT_MON, move, i)
        w(RIGHT_MON + 61, 255)
        call("SetMainCallback2", callback("BattleMainCB2"))


def read_moves():
    return [call("GetMonData", TARGET, 10 + i, 0) for i in range(4)]


def expect_cb(name):
    assert r("gMain", 4, 4) == callback(name), (name, hex(r("gMain", 4, 4)))


def expect_task(name):
    assert r("gTasks", 4) == callback(name) and r("gTasks", 1, 4), (name, hex(r("gTasks", 4)))


def press(key=0, command="RunTasks"):
    w("gMain", key, 2, 0x2E)
    call(command)
    w("gMain", 0, 2, 0x2E)


def restored():
    assert not r("sMonSummaryScreen", 4)
    assert not any(r("gTasks", 1, 40 * i + 4) for i in range(16))
    assert not any(r("gWindows", 4, 12 * i + 8) for i in range(32))
    assert call("CheckHeap") and not r("sMonSpritesGfxManagers", 4)
    if not r("gMonSpritesGfxPtr", 4):
        assert not (r(HEAP) & 1) and r(HEAP + 12, 4) == HEAP


def run_long(name, *args):
    # A full Summary initialization or a bag sort can exceed the normal
    # instruction budget. Keep a bound to catch blocked callbacks.
    for i, value in enumerate(args):
        U.reg_write(UC_ARM_REG_R0 + i, value)
    U.reg_write(UC_ARM_REG_SP, 0x3007800)
    U.reg_write(UC_ARM_REG_LR, 0x3007001)
    U.emu_start(callback(name), 0x3007000, count=5000000)
    assert U.reg_read(UC_ARM_REG_PC) == 0x3007000, (name, hex(U.reg_read(UC_ARM_REG_PC)))


def choose(move, route, target):
    expect_cb("CB2_InitSummaryScreen")
    screen = r("sMonSummaryScreen", 4)
    kind = screen + 0x40BC
    assert screen and r(screen, 4) == PARTY and r(screen + 4, 4) == callback(route)
    assert bytes(U.mem_read(kind, 5)) == bytes((3, 0, 1, 1, 2))
    assert r(kind + 12, 2) == move
    assert bool(r("sMonSpritesGfxManagers", 4)) != bool(r("gMonSpritesGfxPtr", 4))
    run_long("CB2_InitSummaryScreen")
    if "sPaintMap" in sym:
        assert U.mem_read(0x6000000 + 15 * 2048, 2048) == U.mem_read(sym["sPaintMap"], 2048)
    expect_task("Task_SetHandleReplaceMoveInput")
    press()
    expect_task("Task_HandleReplaceMoveInput")
    assert bytes(U.mem_read(screen + 0x68, 8)) == struct.pack("<4H", *BASE)
    assert call("GetSummaryBattleMove", move) == move
    press(DOWN)
    press(DOWN)
    assert r(kind + 14) == 2
    for direction, page in ((LEFT, 1), (LEFT, 0), (RIGHT, 1), (RIGHT, 2)):
        press(direction)
        for _ in range(12):
            press()
        expect_task("Task_HandleReplaceMoveInput")
        assert r(kind + 4) == page and r(kind + 14) == 2
        if page == 0:
            height = 4 if r("gSaveBlockPlayer", 4, 3272) & 128 else 8
            assert r("gWindows", 1, 22 * 12 + 4) == height
            press(UP)
            assert r(kind + 2) == 1
            if target == "back":
                break
    if target == "decline":
        press(DOWN)
        press(DOWN)
        assert r(kind + 14) == 4
    press(B_KEY if target == "back" else A_KEY)
    expect_task("CloseSummaryScreen")
    press()
    expect_cb(route)
    restored()
    slot = 2 if target == "teach" else 4
    assert r("gLastViewedMonIndex") == 1
    assert call("GetMoveSlotToReplace") == r("gSpecialVar_0x8005", 2) == slot
    assert read_moves() == BASE


def tm(target):
    party = bytes(U.mem_read(PARTY, 432))
    item = call("BattleMoveIdToItemId", M("OVERHEAT"))
    assert item == 596  # TM04
    w("gSpecialVar_ItemId", item, 2)
    w("gPartyMenu", 1, 1, 9)
    call("CB2_ShowPartyMenuForItemUse")
    assert call("GetCursorSelectionMonId") == 1
    call("CreateTask", callback("Task_HandleChooseMonInput"), 0)
    call("ItemUseCB_TMHM", 0, callback("Task_HandleChooseMonInput"))
    expect_task("Task_ReplaceMoveYesNo")
    press()
    press()
    expect_task("Task_HandleReplaceMoveYesNoInput")
    press(A_KEY)
    expect_task("Task_ShowSummaryScreenToForgetMove")
    press()
    expect_task("Task_ClosePartyMenuAndSetCB2")
    press()
    expect_cb("CB2_ShowSummaryScreenToForgetMove")
    assert not r("sPartyMenuInternal", 4)
    call("CB2_ShowSummaryScreenToForgetMove")
    choose(M("OVERHEAT"), "CB2_ReturnToPartyMenuWhileLearningMove", target)
    call("CB2_ReturnToPartyMenuWhileLearningMove")
    expect_cb("CB2_InitPartyMenu")
    assert call("GetCursorSelectionMonId") == 1
    # Resume at the point where party graphics have finished loading.
    w("gMain", 19, 1, 0x438)
    call("CB2_InitPartyMenu")
    expect_task("Task_ReturnToPartyMenuWhileLearningMove")
    press()
    if target == "teach":
        expect_task("Task_PartyMenuReplaceMove")
        press()
        expect_task("Task_DoLearnedMoveFanfareAfterText")
        press()
        expect_task("Task_LearnNextMoveOrClosePartyMenu")
        press(A_KEY)
        assert read_moves() == BASE[:2] + [M("OVERHEAT")] + BASE[3:]
        assert call("GetMonData", TARGET, 18, 0) == 0xCF
        assert call("GetMonData", TARGET, 16, 0) == call("CalculatePPWithBonus", M("OVERHEAT"), 0, 2)
        assert call("GetMonData", TARGET, 83, 0)  # Permanent innate still unlocked
        assert call("GetMonData", TARGET, 43, 0) == 63
        assert U.mem_read(PARTY, 72) == party[:72]
    else:
        assert U.mem_read(PARTY, 432) == party
    expect_task("Task_ClosePartyMenuAndSetCB2")
    press()
    expect_cb("CB2_ReturnToBagMenu")
    assert not r("sPartyMenuInternal", 4)
    restored()


for single in (False, True):
    for target in ("teach", "back", "decline"):
        setup(single)
        tm(target)
    passed(f"TM04 returns to the Bag on replace, B or the fifth row with innates {'off' if single else 'on'}.")


def battle_prompt(single, target):
    # Rogue bypasses this optional battle command when all four slots are
    # filled. Exercise it directly so the in-battle chooser is still covered.
    setup(single, True)
    call("AllocateMonSpritesGfx")
    shared = r("gMonSpritesGfxPtr", 4)
    assert shared
    left = bytes(U.mem_read(sym["gBattleMons"], 96))
    party = bytes(U.mem_read(PARTY, 432))
    active = bytes(U.mem_read(RIGHT_MON, 96))
    cmd = "Cmd_yesnoboxlearnmove"
    next_script = SCRIPT + 32
    w(SCRIPT + 1, next_script, 4)
    w("gMoveToLearn", M("FIRE_BLAST"), 2)
    for key in (0, A_KEY, 0):
        press(key, cmd)
    assert r("gBattleScripting", 1, 31) == 3
    choose(M("FIRE_BLAST"), "ReshowBattleScreenAfterMenu", target)
    assert r("gMonSpritesGfxPtr", 4) == shared
    assert call("CheckMemBlock", shared) and call("CheckMemBlock", r(shared, 4))
    call("ReshowBattleScreenAfterMenu")
    expect_cb("CB2_ReshowBattleScreenAfterMenu")
    call(cmd)
    assert r("gBattleScripting", 1, 31) == 3
    assert r("gBattlescriptCurrInstr", 4) == SCRIPT
    # Skip loading the battle scenery and let the final callback hand control back.
    w("gBattleScripting", 20, 1, 33)
    call("CB2_ReshowBattleScreenAfterMenu")
    expect_cb("BattleMainCB2")
    call(cmd)
    assert r("gBattleScripting", 1, 31) == 4 and read_moves() == BASE
    call(cmd)
    if target == "teach":
        assert r("gBattlescriptCurrInstr", 4) == next_script
        assert read_moves() == BASE[:2] + [M("FIRE_BLAST")] + BASE[3:]
        assert bytes(U.mem_read(RIGHT_MON + 12, 8)) == struct.pack("<4H", *read_moves())
        assert call("GetMonData", TARGET, 83, 0)
        assert r(RIGHT_MON + 61) == call("GetMonData", TARGET, 18, 0) == 0xCF
        assert r(RIGHT_MON + 39) == call("GetMonData", TARGET, 16, 0) == call("CalculatePPWithBonus", M("FIRE_BLAST"), 0, 2)
    else:
        assert r("gBattleScripting", 1, 31) == 5
        call(cmd)
        assert r("gBattlescriptCurrInstr", 4) == SCRIPT + 5
        assert U.mem_read(PARTY, 432) == party and U.mem_read(RIGHT_MON, 96) == active
    assert U.mem_read(sym["gBattleMons"], 96) == left and U.mem_read(PARTY, 72) == party[:72]
    call("FreeMonSpritesGfx")
    restored()


for single in (False, True):
    for target in ("teach", "back", "decline"):
        battle_prompt(single, target)
    passed(f"Battle chooser returns and updates only the right ally with innates {'off' if single else 'on'}.")


def level_up(single):
    # Find a real level-up move using the linked learnset.
    setup(single, True)
    for level in range(2, 101):
        w(SCRIPT, level)
        call("SetMonData", TARGET, 43, SCRIPT)
        if call("MonTryLearningNewMove", TARGET, 1) == 0xFFFF:
            break
    else:
        raise AssertionError("Expected a level-up move")
    move = r("gMoveToLearn", 2)
    assert move and move not in BASE
    learned, skipped = SCRIPT + 32, SCRIPT + 64
    U.mem_write(SCRIPT, struct.pack("<BIIB", 0, learned, skipped, 1))
    call("Cmd_handlelearnnewmove")
    expect_cb("BattleMainCB2")
    assert r("gBattlescriptCurrInstr", 4) == skipped and not r("gMoveToLearn", 2)
    assert read_moves() == BASE and not r("sMonSummaryScreen", 4)
    call("SetMonMoveSlot", TARGET, 0, 3)
    call("SetBattleMonMoveSlot", RIGHT_MON, 0, 3)
    w("gBattlescriptCurrInstr", SCRIPT, 4)
    call("Cmd_handlelearnnewmove")
    expect_cb("BattleMainCB2")
    assert r("gBattlescriptCurrInstr", 4) == learned
    assert read_moves() == BASE[:3] + [move] and r(RIGHT_MON + 18, 2) == move
    assert not r("sMonSummaryScreen", 4)

    # Party candy skips both the stat pop-up and replacement chooser. Any
    # access to a missing stat window trips the ClearWindowTilemap guard.
    setup(single)
    previous = bytes(U.mem_read(TARGET, 72))
    assert call("AddBagItem", 113, 1)
    w("gSpecialVar_ItemId", 113, 2)
    w("gPartyMenu", 1, 1, 9)
    call("CB2_ShowPartyMenuForItemUse")
    call("CreateTask", callback("Task_HandleChooseMonInput"), 0)
    run_long("ItemUseCB_RareCandy", 0, callback("Task_HandleChooseMonInput"))
    expect_task("Task_TryLearnNewMoves1")
    press()
    expect_task("Task_TryLearnNewMoves2")
    press(A_KEY)
    expect_task("Task_ClosePartyMenuAfterText")
    press()
    press()
    expect_cb("CB2_ReturnToBagMenu")
    assert call("GetMonData", TARGET, 43, 0) == 64 and read_moves() == BASE
    assert not r("sFinalLevel")
    restored()
    # A subsequent TM must not apply the previous candy's final level.
    U.mem_write(TARGET, previous)
    tm("teach")


for single in (False, True):
    level_up(single)
passed("Normal level-ups fill a free slot, skip replacement in battle and close Rare Candy cleanly.")

# An earlier success left the third slot selected. Force failure of the
# screen allocation, then of its private sprite buffer after the screen fits.
for capacity in (0x1000, 0x5000):
    setup(False)
    call("InitHeap", HEAP, capacity)
    w("sMoveSlotToReplace", 2)
    w("gSpecialVar_0x8005", 2, 2)
    route = "CB2_ReturnToPartyMenuWhileLearningMove"
    call("ShowSelectMovePokemonSummaryScreen", PARTY, 1, 1, callback(route), M("OVERHEAT"))
    expect_cb(route)
    assert r("gLastViewedMonIndex") == 1
    assert call("GetMoveSlotToReplace") == r("gSpecialVar_0x8005", 2) == 4
    assert not call("MonSpritesGfxManager_GetSpritePtr", 0, 1) and read_moves() == BASE
    restored()
passed("A failed Summary or portrait allocation returns Cancel and frees its allocations.")
