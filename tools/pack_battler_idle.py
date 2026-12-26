#!/usr/bin/env python3
"""Losslessly encode supplemental GBA 4bpp frames for LoadBattlerIdle.

The map contains one byte per eight-pixel tile row. A reference selects an
already decoded frame and a small signed translation. Literal words follow
the map. All multibyte values use GBA byte order. No image libraries needed.
"""
import struct  # IDLE_PLAYBACK IDLE_ASSETS
import sys
from pathlib import Path

FRAME = 2048
WORDS = FRAME // 4
LITERAL = 255
BLANK = 254


def encode(base, extra):
    if len(base) not in (FRAME, 2 * FRAME) or len(base) + len(extra) != 4 * FRAME:
        raise ValueError("Expected 1 or 2 base frames and exactly four 64x64 frames in total")
    raw = base + extra
    if len({raw[i:i+FRAME] for i in range(0, len(raw), FRAME)}) != 4:
        raise ValueError("All four idle frames must be distinct")
    words = struct.unpack('<2048I', raw)
    commands = bytearray()
    literals = bytearray()
    for i in range(len(base) // 4, len(words)):
        # In tile order each 8x8 block is 8 words and a band is 64 words.
        x = (i >> 3) & 7
        y = ((i >> 6) & 7) * 8 + (i & 7)
        word = words[i]
        if word == 0:
            commands.append(BLANK)
            continue
        command = LITERAL
        for dy in (0, -1, 1, -2, 2, -3, 3):
            row = y + dy
            if not 0 <= row < 64:
                continue
            for ref in range(i // WORDS):
                index = ref * WORDS + (row >> 3) * 64 + x * 8 + (row & 7)
                centre = words[index]
                left = words[index - 8] if x else 0
                right = words[index + 8] if x < 7 else 0
                window = left | (centre << 32) | (right << 64)
                for dx in (0, -1, 1, -2, 2):
                    if (window >> (32 + 4 * dx)) & 0xFFFFFFFF == word:
                        command = ((dx + 2) << 5) | ((dy + 3) << 2) | ref
                        break
                if command != LITERAL:
                    break
            if command != LITERAL:
                break
        if command == LITERAL:
            literals += struct.pack('<I', word)
        commands.append(command)
    return struct.pack('<HH', len(base) // FRAME, len(extra) // FRAME) + commands + literals


if __name__ == '__main__':
    original, supplement, destination = map(Path, sys.argv[1:])
    destination.write_bytes(encode(original.read_bytes(), supplement.read_bytes()))
