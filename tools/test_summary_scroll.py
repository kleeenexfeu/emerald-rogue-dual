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


# Kleen | A pixel in one repeated corner must never change another one.
# Check the actual map in the ROM, including all 20 rightmost tiles and
# the last row. No 8x8 cell may alias another or run into a map block.
if "sPaintMap" in sym:
    hardware = struct.unpack("<1024H", U.mem_read(sym["sPaintMap"], 2048))
    cells = [hardware[32*y+x] for y in range(20) for x in range(30)]
    assert cells == [(10 << 12) | (240+i) for i in range(600)]
    assert ((cells[-1] & 1023) + 1) * 32 <= 14 * 2048
    for i, name in enumerate(("info", "single", "egg", "skills", "moves", "details")):
        # A partial mask is valid. Validate each enabled input byte-for-byte
        # on Studio builds where the converted source graphics are present.
        address = r("sSummaryPaint", 4, i*4)
        src = Path(f"graphics/summary_screen/{name}_screen.4bpp")
        if address and src.exists():
            assert bytes(U.mem_read(address, 19200)) == src.read_bytes(), name
    passed("Summary paint maps all 38,400 pixels independently and matches the enabled source layers.")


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

# The portrait footer and the old Effect box now share a full-width panel.
# Place guard tiles on both sides to detect any stray writes on repaints.
size = 30 * 6 * 32
guard = b"\x76" * 32
window(1, 30, 6, tiles)
for addr in (tiles - 32, tiles + size):
    U.mem_write(addr, guard)


# Derive the frame from the ROM art. The editor allows arbitrary pixel
# indices, including completely transparent tiles. An empty description
# exercises all nine tile placements before any glyphs cover the artwork.
def expanded_frame(art):
    base = b"".join(art[(3 * y + x) * 32:(3 * y + x + 1) * 32]
                    for y in (0, 1, 1, 1, 1, 2)
                    for x in (0, *([1] * 28), 2))
    if "sDetailsPaint" not in sym:
        return base
    # Studio keeps a distinct pixel for every location. Overlay the final
    # six rows of tiles, treating the two 4-bit pixels in a byte separately.
    layer = U.mem_read(sym["sDetailsPaint"] + 14 * 30 * 32, len(base))
    return bytes(((a & 15) or (b & 15)) | ((a & 240) or (b & 240))
                 for a, b in zip(layer, base))


frame_addr = sym["sSummaryDescriptionFrame"]
original = bytes(U.mem_read(frame_addr, 9 * 32))
U.mem_write(text, b"\xff")
try:
    # Distinct corner/edge/center patterns catch accidentally mirrored,
    # swapped or skipped tiles even when the real PNG is a solid color.
    for art in (bytes(i % 256 for i in range(9 * 32)), bytes(9 * 32), original):
        U.mem_write(frame_addr, art)
        call("StartMoveScroll", 1, text)
        assert pixels(30, 6) == expanded_frame(art)
finally:
    U.mem_write(frame_addr, original)
bare_frame = expanded_frame(original)
passed("Custom and transparent summary frames repeat all nine tiles and clear old pixels.")


def move_pixels():
    frame = pixels(30, 6)
    for addr in (tiles - 32, tiles + size):
        assert bytes(U.mem_read(addr, 32)) == guard
    for y in (0, 47):
        assert row(frame, 30, y) == row(bare_frame, 30, y)
    assert frame != bare_frame
    return frame


heat_wave = call("GetSummaryMoveDescription", M("HEAT_WAVE"))
call("StartMoveScroll", 1, heat_wave)
still = move_pixels()
for _ in range(400):
    call("UpdateMoveScroll", 1)
assert still == move_pixels()
passed("Heat Wave stays still inside the full-width description frame.")

# Exercise automatic overflow independently of the font selected in Studio.
# The numbered words ensure that even equal-length pages have different pixels.
U.mem_write(text, b"\xfe".join(bytes((0xa1 + i % 10,)) + b"\xbb" * 5 for i in range(65))
            + b"\0" + b"\xd1" * 64 + b"\xff")
call("StartMoveScroll", 1, text)
first = move_pixels()
for page in range(12):
    current = move_pixels()
    for _ in range(239):
        call("UpdateMoveScroll", 1)
    assert current == move_pixels()
    call("UpdateMoveScroll", 1)
    assert move_pixels() != current
    if first == move_pixels():
        break
else:
    raise AssertionError("Move pages did not loop")
call("StartMoveScroll", 1, text)
call("StopDescriptionScrolling")
for _ in range(250):
    call("UpdateMoveScroll", 1)
assert first == move_pixels()
call("StartMoveScroll", 1, heat_wave)
assert still == move_pixels()
passed("Custom moves page, loop and reset without overwriting adjacent tiles.")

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

# Run the shipping word wrapper on every description at the largest
# allowed inset. Verify actual glyph widths and progress, including the
# last three custom IDs. A long user edit can legally span several pages.
def measure_description(ptr, move):
    cursor = ptr
    count = 0
    while r(cursor) != 0xff:
        next_ptr = call("FitSummaryMoveLine", scratch, cursor, 1, 220)
        start, chars, width = struct.unpack("<IHH", U.mem_read(scratch, 8))
        assert cursor <= start < next_ptr and next_ptr >= start + chars, move
        assert chars <= 240 and width <= 220, move
        omitted = bytes(U.mem_read(cursor, start - cursor)) if start > cursor else b""
        if next_ptr > start + chars:
            omitted += bytes(U.mem_read(start + chars, next_ptr - start - chars))
        assert set(omitted) <= {0, 0xfe}, move
        count += 1
        cursor = next_ptr
    assert count, move
    return count


page_lines = []
# Verify both the extended entries and the original compact fallbacks.
for kind, limit, offset in (("Move", M("SWIRLING_BLADE") + 1, 1),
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
            page_lines.append(measure_description(actual, index))
    passed(f"{kind} descriptions verified, including {revised} summary overrides.")

# Kleen | Both menus must stop promising boosts and shortcuts when disabled.
flags = r("gSaveBlockPlayerPtr", 4) + 3272
for move, label in ((M("ICE_BURN"), "sStandardIceBurn"),
                    (M("FREEZE_SHOCK"), "sStandardFreezeShock")):
    compact = r("gMoveDescriptionPointers", 4, (move - 1) * 4)
    full = r("sSummaryMoveDescriptions", 4, move * 4)
    for mask in (0, 256, 0):
        w(flags, mask, 4)
        assert call("GetDisplayedMoveDescription", move) == (sym[label] if mask else compact)
        assert call("GetSummaryMoveDescription", move) == (sym[label] if mask else full)
    assert call("GetStringWidth", 1, sym[label], 0) <= 148
passed("Ice Burn and Freeze Shock follow the charge setting in both text formats.")

# Kleen | Max IDs are beyond both regular move-description tables. Verify
# each real entry and measure the two lines against the Summary text area.
for move in range(M("MAX_GUARD"), M("G_MAX_RAPID_FLOW") + 1):
    ptr = call("GetSummaryMoveDescription", move)
    assert ptr == r("sMaxMoveDescriptions", 4, (move - M("MAX_GUARD")) * 4)
    content = bytes(U.mem_read(ptr, 128)).split(b"\xff")[0]
    assert content and content.count(b"\xfe") <= 1
    page_lines.append(measure_description(ptr, move))
passed(f"{sum(n <= 3 for n in page_lines)}/{len(page_lines)} moves fit one page with 10 px margins. All lines fit.")


def check_info_page():
    # Keep the actual window allocator, text renderer and scrolling code.
    # Supply zeroed RAM for the BIOS fills and track sprite visibility.
    screen = 0x2020000
    maps, lines = [], []

    def icons():
        # Release builds inline the position and visibility helpers.
        sprites = [sym["gSprites"] + i * 68 for i in range(3)]
        return [(r(s + 32, 2), r(s + 34, 2)) for s in sprites if not r(s + 62) & 4]

    def render(uc, pc, size, data):
        a, b, x, y = [uc.reg_read(UC_ARM_REG_R0 + i) for i in range(4)]
        if pc == sym["AddTextPrinterParameterized4"]:
            if a == 22:
                lines.append(y)
            return
        if pc == sym["LZDecompressWram"]:
            maps.append(a)
        uc.reg_write(UC_ARM_REG_R0, int(pc == sym["IsTerastallizeEnabled"]))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    targets = ("CpuSet", "LZDecompressWram", "IsTerastallizeEnabled", "AddTextPrinterParameterized4")
    hooks = [U.hook_add(UC_HOOK_CODE, render, begin=sym[n], end=sym[n]) for n in targets]
    U.ctl_flush_tb()
    for single in (False, True):
        init()
        call("InitHeap", 0x2025000, 0xC000)
        call("SetDefaultFontsPointer")
        w("sMonSummaryScreen", screen, 4)
        call("CreateMon", screen + 12, S("KYUREM_COMPLETE"), 84, 31, 1, 123, 1, 0)
        assert call("UnlockMonInnate", screen + 12, A("THERMAL_MASTERY"))
        before = bytes(U.mem_read(screen + 12, 72))
        w(flags, 128 if single else 0, 4)
        w(screen + 0x40F4, 1, 2)
        call("DecompressGraphics")
        assert maps.pop() == sym["sSingleAbilityInfoTilemap" if single else "gSummaryPage_Info_Tilemap"]
        call("ResetWindows")
        U.mem_write(screen + 0x40DA, bytes([0, 1, 2]))  # Type, second type and Tera sprites
        call("SetMonTypeIcons")
        y = 56 if single else 40
        assert icons() == [(136, y), (176, y), (216, y)], icons()
        w(screen + 0x58, 1)  # Browse directly to an egg.
        call("SetMonTypeIcons")
        assert icons() == [(136, 56)]  # Egg background always uses the original row.
        w(screen + 0x58, 0)

        lines.clear()
        w(screen + 0x40F4, 0, 2)
        for _ in range(5):
            call("ExtractMonDataToSummaryStruct", screen + 12)
        for part in ("PrintMonOTName", "PrintMonOTID", "PrintMonAbilityName",
                     "PrintMonAbilityDescription", "BufferMonTrainerMemo", "PrintMonTrainerMemo"):
            call(part)
        assert sorted(lines) == ([1, 17] if single else [1, 16, 32, 48]), lines
        assert r("gWindows", 1, 9 * 12 + 2) * 8 + 8 == y
        windows = sym["gWindows"] + 20 * 12
        pos = [(r(windows + i * 12 + 2), r(windows + i * 12 + 4)) for i in range(4)]
        assert pos == ([(4, 2), (4, 2), (9, 4), (14, 6)] if single else
                       [(2, 2), (2, 2), (6, 8), (14, 6)])
        if single:
            addr = r(windows + 2 * 12 + 8, 4)
            first = U.mem_read(addr, 2 * block)
            guard = U.mem_read(addr + 2 * block, 2 * block)
            changed = False
            for _ in range(1500):
                call("UpdateDescriptionScrolling")
                data = U.mem_read(addr, 2 * block)
                assert data[:block] == first[:block]
                assert U.mem_read(addr + 2 * block, 2 * block) == guard
                if data != first:
                    changed = True
                elif changed:
                    break
            assert changed and data == first
        assert before == U.mem_read(screen + 12, 72)
    for hook in hooks:
        U.hook_del(hook)
    passed("Single and dual Info pages align types, clear egg badges and keep scrolling in bounds.")


check_info_page()


def check_max_summary():
    # A switched-in right battler occupies party slot 4 and menu row 1.
    # A second Rayquaza on the bench must not inherit the presentation.
    init()
    call("SetDefaultFontsPointer")
    screen = 0x2020000
    party = sym["gPlayerParty"]
    mode = screen + 0x40BC
    state = screen + 0x40F4
    w("sMonSummaryScreen", screen, 4)
    w(screen, party, 4)
    w(mode, 1)  # SUMMARY_MODE_LOCK_MOVES
    w(mode + 4, 2)  # PSS_PAGE_BATTLE_MOVES
    w("gMain", 2, 1, 0x439)  # inBattle
    w("gBattleTypeFlags", 1, 4)
    w("gBattlersCount", 4)
    w("gBattlerPartyIndexes", 4, 2, 4)
    U.mem_write(sym["gBattlePartyCurrentOrder"], bytes.fromhex("04 23 15"))
    w("gBattleSpritesDataPtr", 0x2026000, 4)
    w(0x2026000, 0x2026100, 4)
    mon(2, "RAYQUAZA", "AIR_LOCK")
    base = [M(n) for n in ("DRAGON_ASCENT", "AIR_SLASH", "PROTECT", "DRAGON_CLAW")]
    active = sym["gBattleMons"] + 2 * 96
    U.mem_write(active + 12, struct.pack("<4H", *base))
    U.mem_write(active + 37, bytes([3, 12, 9, 14]))
    w(screen + 0x56, S("RAYQUAZA"), 2)
    for slot in (0, 1, 4):
        w(screen + 0x5100, S("RAYQUAZA"), 2)
        call("SetMonData", party + slot * 72, 8, screen + 0x5100)
        U.mem_write(party + slot * 72 + 62, struct.pack("<HH", 100, 100))

    window(0, 30, 6, tiles)
    window(14, 20, 2, scratch)  # Painted header underneath the power and accuracy labels.
    powers, splits, descriptions, names = [], [], [], []
    palette = 2 * (256 + 16 * 3)
    def render(uc, pc, size, data):
        a, b, x, y = [uc.reg_read(UC_ARM_REG_R0 + i) for i in range(4)]
        if pc == sym["AddTextPrinterParameterized4"]:
            ptr = r(uc.reg_read(UC_ARM_REG_SP) + 16, 4)
            content = bytes(uc.mem_read(ptr, 80)).split(b"\xff")[0]
            if a == 14 and x in (47, 71, 115, 139) and y == 1:
                powers.append(content)
            elif x == 0 and b == 7:
                names.append(ptr)
            elif a == 0 and x >= 3 and y in (0, 8, 16, 24, 32):
                descriptions.append(content)
        elif pc == sym["ShowSplitIcon"]:
            splits.append(a)
        elif pc == sym["CpuSet"]:  # Emulate the BIOS transfer, not the tint.
            length = (x & 0x1FFFFF) * (4 if x & 0x4000000 else 2)
            uc.mem_write(b, bytes(uc.mem_read(a, length)))
        uc.reg_write(UC_ARM_REG_R0, 3 if pc == sym["IndexOfSpritePaletteTag"] else 0)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    targets = ("AddWindowFromTemplateList", "AddTextPrinterParameterized4",
               "ShowSplitIcon", "PutWindowTilemap", "ScheduleBgCopyTilemapToVram",
               "FillWindowPixelRect", "GetIndividualMonPalette", "LoadCompressedSpritePaletteWithTag",
               "IndexOfSpritePaletteTag", "SetMultiuseSpriteTemplateToPokemon", "CpuSet")
    hooks = [U.hook_add(UC_HOOK_CODE, render, begin=sym[n], end=sym[n]) for n in targets]
    U.ctl_flush_tb()

    def portrait(tinted):
        # Start with a white portrait and guard the palettes on both sides.
        U.mem_write(sym["gPlttBufferUnfaded"] + palette - 2, b"\xff\x7f" * 18)
        w(state, 1, 2)
        call("LoadMonGfxAndSprite", screen + 12, state)
        color = 31 | (23 << 5) | (26 << 10) if tinted else 0x7FFF
        result = struct.unpack("<18H", U.mem_read(sym["gPlttBufferUnfaded"] + palette - 2, 36))
        assert result == (0x7FFF,) + (color,) * 16 + (0x7FFF,), result

    w(mode + 2, 1)
    assert call("GetSummaryBattleMove", base[0]) == base[0]
    call("PrepareBattlerForDynamax", 2)
    before = bytes(U.mem_read(party, 432)), bytes(U.mem_read(active, 96))
    for slot in (0, 1, 4, 1):
        w(mode + 2, slot)
        assert call("GetSummaryMaxBattler") == (2 if slot == 1 else 4)
        portrait(slot == 1)
        if slot != 1:
            assert call("GetSummaryBattleMove", base[0]) == base[0]
            continue
        w(state, 1, 2)
        call("ExtractMonDataToSummaryStruct", screen + 12)
        assert bytes(U.mem_read(screen + 0x68, 12)) == struct.pack("<4H4B", *base, 3, 12, 9, 14)
        for i, effect in enumerate(("MAX_AIRSTREAM", "MAX_AIRSTREAM", "MAX_GUARD", "MAX_WYRMWIND")):
            display = call("GetSummaryBattleMove", base[i])
            assert display == M(effect)
            call("PrintMoveNameAndPP", i)
            descriptions.clear()
            call("PrintMoveDetails", base[i])
            full = call("GetMaxMoveName", display)
            expected = full if call("GetStringWidth", 7, full, 0) <= 72 else sym["gMoveNames"] + display * 13
            assert names[-1] == expected, (i, names[-1], expected, full, call("GetStringWidth", 7, full, 0))
            desc = call("GetSummaryMoveDescription", display)
            expected_desc = bytes(U.mem_read(desc, 128)).split(b"\xff")[0]
            assert b"\0".join(descriptions) == expected_desc.replace(b"\xfe", b"\0"), (descriptions, expected_desc)
        assert powers[-8::2] == [b"\xa2\xa5\xa1", b"\xa2\xa4\xa1", b"\xae"*3, b"\xa2\xa4\xa1"], powers
        assert splits[-4:] == [0, 1, 2, 0], splits

    assert before == (bytes(U.mem_read(party, 432)), bytes(U.mem_read(active, 96)))
    w(active, S("CHARIZARD_GIGANTAMAX"), 2)
    assert call("GetSummaryBattleMove", M("FLAMETHROWER")) == M("G_MAX_WILDFIRE")
    w(active, S("RAYQUAZA"), 2)
    for field in (mode + 1, screen + 0x40F6, screen + 0x40F8):  # Box, catch, Safari
        w(field, 1)
        assert call("GetSummaryBattleMove", base[0]) == base[0]
        w(field, 0)
    call("UndoDynamax", 2)
    portrait(False)
    assert call("GetSummaryBattleMove", base[0]) == base[0]
    for hook in hooks:
        U.hook_del(hook)
    passed("Summary follows a reordered Max user, protects teammates and restores the normal palette and moves.")


check_max_summary()
