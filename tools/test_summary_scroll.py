"""Test the compiled summary and tutor UI in RAM, including all intermediate scroll frames."""

from pathlib import Path  # SUMMARY_SCROLLING
from rogue_test_report import passed  # BUILD_WORKFLOW

exec(Path("tools/test_dual_abilities.py").read_text().split("def innate(")[0])

init()
call("SetDefaultFontsPointer")
w("sMonSummaryScreen", 0x2020000, 4)
tiles = 0x2019000
scratch = 0x201B000
text = 0x201C000


def window(index, width, height, addr):
    U.mem_write(sym["gWindows"] + 12 * index,
                struct.pack("<6BHI", 0, 0, 0, width, height, 6, 0, addr))
    U.mem_write(addr, bytes(width * height * 32))


def skip_dma(uc, pc, size, data):
    if pc == sym["FillWindowPixelBuffer"]:
        win = sym["gWindows"] + 12 * uc.reg_read(UC_ARM_REG_R0)
        fill = bytes([uc.reg_read(UC_ARM_REG_R1) & 0xFF])
        U.mem_write(r(win + 8, 4), fill * (r(win + 3) * r(win + 4) * 32))
    uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))


for name in ("CopyWindowToVram", "CopyWindowRectToVram", "FillWindowPixelBuffer"):
    U.hook_add(UC_HOOK_CODE, skip_dma, begin=sym[name], end=sym[name])


def pixels(width, height):
    return bytes(U.mem_read(tiles, width * height * 32))


def row(data, width, y):
    pos = ((y // 8) * width * 8 + y % 8) * 4
    return b"".join(data[pos + x * 32:pos + x * 32 + 4] for x in range(width))


# Names and the Locked label occupy the first half of each four-tile band.
window(1, 18, 8, tiles)
block = 18 * 2 * 32
for offset in (0, 2 * block):
    U.mem_write(tiles + offset, b"\x76" * block)
call("StartAbilityScroll", 1, 0, sym["sSummaryTrinityCore"], 0)
call("StartAbilityScroll", 1, 1, sym["sSummaryThermalMastery"], 13)
first = pixels(18, 8)
changed = [False, False]
looped = [False, False]
for frame in range(1500):
    for i in range(2):
        call("UpdateAbilityScroll", 1, i)
    data = pixels(18, 8)
    for i in range(2):
        a = i * 2 * block
        b = a + block
        assert data[a:b] == first[a:b]
        assert not any(row(data, 18, 31 + 32 * i))
        band = data[b:b + block]
        if band != first[b:b + block]:
            assert frame >= 60
            changed[i] = True
        elif changed[i]:
            looped[i] = True
    if all(looped):
        break
assert all(looped)
call("StopDescriptionScrolling")
for i in range(2):
    call("UpdateAbilityScroll", 1, i)
assert data == pixels(18, 8)
passed("Both ability rows scroll and loop within their borders, leaving names intact.")

# Use window zero as an already allocated, unmapped line buffer.
window(0, 20, 2, scratch)
window(1, 20, 4, tiles)
heat_wave = call("GetSummaryMoveDescription", M("HEAT_WAVE"))
call("StartMoveScroll", 1, heat_wave)
still = pixels(20, 4)
assert any(still)
for _ in range(400):
    call("UpdateMoveScroll", 1)
assert still == pixels(20, 4)
passed("Short Heat Wave description stays still")

# Word wrap, forced newlines and a word wider than the full box.
U.mem_write(text, b"\xbb" * 10 + b"\0" + b"\xd1" * 50 + b"\xfe\xbb\xff")
assert call("DrawMoveLine", 0, 0, text) == text + 11
end = call("DrawMoveLine", 0, 0, text + 11)
assert text + 11 < end < text + 61
assert call("DrawMoveLine", 0, 0, text + 60) == text + 62
passed("Word boundaries, long words and manual line breaks")

for name in ("sSummaryAbsoluteZero", "sSummaryRoarOfTime"):
    window(1, 20, 4, tiles)
    call("StartMoveScroll", 1, sym[name])
    first = pixels(20, 4)
    changed = False
    for frame in range(1300):
        call("UpdateMoveScroll", 1)
        data = pixels(20, 4)
        assert not any(row(data, 20, 0) + row(data, 20, 31))
        for y in range(32):
            line = row(data, 20, y)
            assert not any(line[:3] + line[-3:])
        if data != first:
            assert frame >= 90
            changed = True
        elif changed:
            break
    assert changed and data == first, name
passed("Moves wrap, pause, scroll and loop inside the box. Heat Wave stays still.")

# Kleen | The tutor shares a 16x12-tile window with price, stats and icons.
# Protect all eight header rows and check the scroll one pixel at a time.
state = 0x201D000
window(0, 16, 2, scratch)
window(1, 16, 12, tiles)
U.mem_write(state, bytes(12))  # The existing scratch window is slot zero.
header = b"\x76" * (16 * 8 * 32)
blank = b"\x11" * (16 * 4 * 32)
U.mem_write(tiles, header + blank)
call("StartMoveDescriptionScroll", state, 1, sym["sSummaryAbsoluteZero"], 1)
first = prev = pixels(16, 12)
assert first[:len(header)] == header and first[len(header):] != blank
steps = 0
for frame in range(1300):
    call("UpdateMoveDescriptionScroll", state, 1, 1)
    data = pixels(16, 12)
    assert data[:len(header)] == header
    if data == first and steps:
        break
    if data != prev:
        assert frame >= 90
        for y in range(64, 95):
            assert row(data, 16, y) == row(prev, 16, y + 1)
        steps += 1
        prev = data
assert steps >= 16 and data == first
passed("Tutor scrolls one pixel at a time and loops without changing price, stats or icons.")

for _ in range(175):
    call("UpdateMoveDescriptionScroll", state, 1, 1)
still = pixels(16, 12)
assert still != first
w(state, 0, 4)  # Cursor moved onto Cancel.
for _ in range(200):
    call("UpdateMoveDescriptionScroll", state, 1, 1)
assert pixels(16, 12) == still
U.mem_write(tiles, header + blank)
call("StartMoveDescriptionScroll", state, 1, heat_wave, 1)
still = pixels(16, 12)
assert still != header + blank and not r(state, 4)
for _ in range(400):
    call("UpdateMoveDescriptionScroll", state, 1, 1)
assert pixels(16, 12) == still
passed("Tutor stops on Cancel and keeps short descriptions still.")

# Verify both the extended entries and the original compact fallbacks.
for kind, limit, offset in (("Move", M("ABSOLUTE_ZERO") + 1, 1),
                            ("Ability", ids["ABILITIES_COUNT"], 0)):
    revised = 0
    for index in range(1, limit):
        extra = r(f"sSummary{kind}Descriptions", 4, index * 4)
        compact = r(f"g{kind}DescriptionPointers", 4, (index - offset) * 4)
        actual = call(f"GetSummary{kind}Description", index)
        tweak = {("Ability", A("ILLUSION")): (1, "sIllusionBoostDescription"),
                 ("Move", M("ELECTRO_BALL")): (2, "sSpeedBallDescription")}.get((kind, index))
        if tweak:
            mask, label = tweak
            assert actual == sym[label]
            if kind == "Move":
                assert call("GetDisplayedMovePower", index) == 80
                assert call("GetStringWidth", 1, actual, 0) <= 148
            flags = r("gSaveBlockPlayerPtr", 4) + 3272
            w(flags, mask, 4)
            actual = call(f"GetSummary{kind}Description", index)
            if kind == "Move":
                assert call("GetDisplayedMovePower", index) == 1
            w(flags, 0, 4)
        assert actual == (extra or compact), (kind, index)
        if extra:
            revised += 1
            if kind == "Move":
                # Hand-set line breaks must not cause another unwanted wrap.
                assert call("GetStringWidth", 1, extra, 0) <= 148, index
    passed(f"{kind} descriptions verified, including {revised} summary overrides.")
