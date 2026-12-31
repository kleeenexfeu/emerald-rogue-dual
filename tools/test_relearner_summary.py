"""Drive Move Relearner / tutor callbacks into and out of the linked Summary screen."""

from pathlib import Path

exec(Path("tools/test_dual_abilities.py").read_text().split("def innate(")[0])

A_KEY, B_KEY, RIGHT, LEFT, DOWN = 1, 2, 16, 32, 128
HEAP_SIZE = 0x1C000
PARTY = sym["gPlayerParty"]
TARGET = PARTY + 72
MONEY = sym["gSaveBlockWorld"] + 0xC28
MOVE1, PP2, PP_BONUSES = 10, 15, 18
BASE = [M(move) for move in ("TACKLE", "GROWL", "EMBER", "SCRATCH")]
IDLE, CONFIRM, EXIT, SHOW_SUMMARY, RETURN_FROM_SUMMARY = 4, 9, 15, 20, 28
RESUME = "CB2_InitLearnMoveReturnFromSelectMove"

# Kleen | The ROM runs menus, text, fades, sprites, tasks and VBlank callbacks.
# Only stand in for BIOS transfers, affine graphics, DMA, decompression and sound.
for addr, size in ((0x5000000, 0x1000), (0x6000000, 0x18000), (0x7000000, 0x1000)):
    U.mem_map(addr, size)


def hardware(uc, pc, size, data):
    if pc in (sym["CpuSet"], sym["CpuFastSet"]):
        source, dest, control = [uc.reg_read(UC_ARM_REG_R0 + i) for i in range(3)]
        width = 4 if pc == sym["CpuFastSet"] or control & (1 << 26) else 2
        count = control & 0x1fffff
        fill = control & (1 << 24)
        if count:
            payload = bytes(uc.mem_read(source, width if fill else count * width))
            uc.mem_write(dest, payload * count if fill else payload)
    uc.reg_write(UC_ARM_REG_R0, 0)
    uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))


for name in ("CpuSet", "CpuFastSet", "LZ77UnCompWram", "LZ77UnCompVram",
             "RequestDma3Copy", "RequestDma3Fill", "PlaySE", "PlayCry_Normal",
             "ObjAffineSet", "PlayCry_ByMode", "StopCryAndClearCrySongs"):
    if name in sym:
        U.hook_add(UC_HOOK_CODE, hardware, begin=sym[name], end=sym[name])


def frame(key=0):
    # Supply the five key fields produced by ReadKeys.
    for offset in range(0x28, 0x32, 2):
        w("gMain", key, 2, offset)
    invoke(r("gMain", 4, 4))
    if r("gMain", 4, 12):
        invoke(r("gMain", 4, 12))


def invoke(cb):
    U.reg_write(UC_ARM_REG_SP, 0x3007800)
    U.reg_write(UC_ARM_REG_LR, 0x3007001)
    try:
        U.emu_start(cb, 0x3007000, count=5000000)
    except UcError:
        print(hex(cb), hex(U.reg_read(UC_ARM_REG_PC)), hex(U.reg_read(UC_ARM_REG_LR)))
        raise
    assert U.reg_read(UC_ARM_REG_PC) == 0x3007000, (hex(cb), hex(U.reg_read(UC_ARM_REG_PC)))


def fade():
    for _ in range(32):
        if not (r("gPaletteFade", 1, 7) & 128):
            return
        frame()
    raise AssertionError("Fade did not complete")


def expect(name):
    assert r("gMain", 4, 4) == sym[name] | 1, (name, hex(r("gMain", 4, 4)))


def state():
    expect("CB2_MoveRelearnerMain")
    return r(r("sMoveRelearnerStruct", 4))


def until(target):
    for _ in range(150):
        if state() == target:
            return
        frame(A_KEY)
    raise AssertionError((state(), target))


def setup(kind, single):
    U.mem_write(0x2000000, bytes(0x40000))
    U.mem_write(0x3000000, bytes(0x8000))
    for block in ("World", "Player", "Pc"):
        w("gSaveBlock" + block + "Ptr", sym["gSaveBlock" + block], 4)
    call("SaveBlockRogue_UpdatePointers")
    call("InitHeap", sym["gHeap"], HEAP_SIZE)
    call("ResetTasks")
    call("SetDefaultFontsPointer")
    w("gPlayerPartyCount", 2)
    call("CreateMon", PARTY, S("PIKACHU"), 84, 31, 1, 123, 1, 0)
    call("CreateMon", TARGET, S("CHARIZARD"), 84, 31, 1, 456, 1, 0)
    assert call("UnlockMonInnate", TARGET, call("GetSpeciesInnate", S("CHARIZARD")))
    for i, move in enumerate(BASE):
        call("SetMonMoveSlot", TARGET, move, i)
    # Three PP Ups in each slot. Growl has 64 PP with the bonus.
    for field, value in ((PP_BONUSES, 255), (PP2, 32 if single else 64)):
        w("gStringVar1", value)
        call("SetMonData", TARGET, field, sym["gStringVar1"])
    w("gSaveBlockPlayer", 128 if single else 0, 4, 3272)
    call("SetMoney", MONEY, 90000)
    if kind == "Relearn":
        call("ReturnToPartyMenuSubMenu")
        frame()
        expect("CB2_UpdatePartyMenu")
        fade()
        frame(DOWN)
        assert call("GetCursorSelectionMonId") == 1
        # Kleen | Select Relearn below Summary and Switch through the
        # actual popup. Its input task must stop before party data is freed.
        frame(A_KEY)
        frame()
        popup = sym["Task_HandleSelectionMenuInput"] | 1
        assert call("FuncIsActiveTask", popup)
        frame(DOWN)
        frame(DOWN)
        assert call("Menu_GetCursorPos") == 2
        frame(A_KEY)
        assert not call("FuncIsActiveTask", popup)
        fade()
        frame()
        frame()
    else:
        call("TeachMoveSetContextTutorMove")
        call("TeachMoveFromContext")
        for _ in range(32):
            call("UpdatePaletteFade")
            call("TransferPlttBuffer")
        call("RunTasks")
    expect("CB2_InitLearnMove")
    frame()
    until(IDLE)
    if kind == "Tutor":
        frame(RIGHT)
        until(IDLE)
    frame(DOWN)


def page(key, expected):
    frame(key)
    for _ in range(32):
        if call("FuncIsActiveTask", sym["Task_HandleReplaceMoveInput"] | 1):
            break
        frame()
    else:
        raise AssertionError("Summary never resumed move selection")
    assert r(r("sMonSummaryScreen", 4) + 0x40C0) == expected


def choose(selected, action, single):
    expect("CB2_InitSummaryScreen")
    screen = r("sMonSummaryScreen", 4)
    assert screen and r(screen, 4) == PARTY and r(screen + 4, 4) == sym[RESUME] | 1
    assert r(screen + 0x40BE) == 1 and r(screen + 0x40C8, 2) == selected
    frame()
    frame()
    fade()
    assert call("FuncIsActiveTask", sym["Task_HandleReplaceMoveInput"] | 1)
    assert U.mem_read(screen + 0x68, 8) == struct.pack("<4H", *BASE)
    page(LEFT, 1)
    page(LEFT, 0)
    assert r("gWindows", 1, 9 * 12 + 2) == (6 if single else 4)
    if action == "back":
        frame(B_KEY)
    else:
        page(RIGHT, 1)
        page(RIGHT, 2)
        for _ in range(4 if action == "decline" else 1):
            frame(DOWN)
        frame(A_KEY)
    fade()
    frame()


def empty_heap():
    assert call("CheckHeap")
    assert not r("gHeap") & 1 and r("gHeap", 4, 12) == sym["gHeap"]


def roundtrip(kind, single, action):
    before = bytes(U.mem_read(PARTY, 432))
    selected = call("GetCurrentSelectedMove")
    position = r("sMoveRelearnerMenuSate", 4)
    assert 0 < selected < 0xFFFF and selected not in BASE and position
    frame(A_KEY)
    until(CONFIRM)
    frame(A_KEY)
    until(SHOW_SUMMARY)
    fade()
    # A previous choice must never be reused after a failed allocation.
    w("gSpecialVar_0x8005", 2, 2)
    w("sMoveSlotToReplace", 2)
    blocks = []
    if action == "no room":
        while True:
            block = call("Alloc_", 0x3000, 0)
            if not block:
                break
            blocks.append(block)
        assert blocks
    frame()
    assert not r("sMoveRelearnerStruct", 4) and not r("gMain", 4, 12)
    assert r("gSpecialVar_0x8004", 2) == 1
    if blocks:
        for block in blocks:
            call("Free", block)
    else:
        choose(selected, action, single)
    expect(RESUME)
    assert not r("sMonSummaryScreen", 4) and not r("sMonSpritesGfxManagers", 4)
    assert not any(r("gTasks", 1, i * 40 + 4) for i in range(16))
    assert not any(r("gWindows", 4, i * 12 + 8) for i in range(32))
    empty_heap()
    assert r("gLastViewedMonIndex") == 1
    slot = 1 if action in ("teach", "failed return") else 4
    assert call("GetMoveSlotToReplace") == r("gSpecialVar_0x8005", 2) == slot
    assert U.mem_read(PARTY, 432) == before and call("GetMoney", MONEY) == 90000
    if action == "failed return":
        # Summary accepted a replacement, but there is no space to rebuild the tutor.
        hold = call("Alloc_", HEAP_SIZE - 16, 0)
        assert hold
        frame()
        call("Free", hold)
        expect("CB2_ReturnToField")
        assert r("gSpecialVar_0x8005", 2) == 4 and not r("gSpecialVar_0x8006", 2)
        assert not r("sMoveRelearnerStruct", 4) and not r("sMoveRelearnerMenuSate", 1, 5)
        assert U.mem_read(PARTY, 432) == before and call("GetMoney", MONEY) == 90000
        empty_heap()
        return
    frame()
    assert state() == RETURN_FROM_SUMMARY
    assert r("sMoveRelearnerMenuSate", 4) == position
    assert call("GetCurrentSelectedMove") == selected
    assert r("gMain", 4, 12) == sym["VBlankCB_MoveRelearner"] | 1
    until(IDLE)
    assert r("gSpecialVar_0x8006", 2) == (action == "teach")
    assert call("CheckHeap")
    if action != "teach":
        assert U.mem_read(PARTY, 432) == before
        assert call("GetMoney", MONEY) == 90000
        assert call("GetCurrentSelectedMove") == selected
        return
    assert U.mem_read(PARTY, 72) == before[:72]
    moves = [call("GetMonData", TARGET, MOVE1 + i, 0) for i in range(4)]
    assert moves == [BASE[0], selected, *BASE[2:]]
    assert call("GetMonData", TARGET, PP_BONUSES, 0) == 0xF3
    pp = call("CalculatePPWithBonus", selected, 0, 1)
    assert call("GetMonData", TARGET, PP2, 0) == (pp // 2 if single and kind == "Relearn" else pp)
    price = call("Rogue_CalculateMovePrice", selected)
    assert price > 0 and call("GetMoney", MONEY) == (90000 - price if kind == "Tutor" else 90000)


def leave(kind):
    frame(B_KEY)
    until(EXIT)
    fade()
    frame()
    assert not r("sMoveRelearnerStruct", 4) and not r("gMain", 4, 12)
    assert not r("sMoveRelearnerMenuSate", 1, 5)
    if kind == "Relearn":
        expect("CB2_InitPartyMenu")
        frame()
        fade()
        expect("CB2_UpdatePartyMenu")
        assert call("GetCursorSelectionMonId") == 1
    else:
        expect("CB2_ReturnToField")
        assert r("gFieldCallback", 4) == sym["FieldCB_ContinueScriptHandleMusic"] | 1
        empty_heap()


for kind in ("Relearn", "Tutor"):
    for single in (False, True):
        setup(kind, single)
        for action in ("no room", "back", "decline", "teach"):
            roundtrip(kind, single, action)
        leave(kind)
    passed(f"{kind} handles Summary selection, cancellation, PP and cost with innates on and off.")

setup("Tutor", True)
roundtrip("Tutor", True, "failed return")
passed("A failed return from Summary leaves the party and tutor fee untouched.")
