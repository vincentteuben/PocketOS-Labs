#!/usr/bin/env python3
"""Packs the sounds of HELLYARD into src/apps/hellyard/sounds.bin.

    pack_hellyard_sounds.py <folder>

The folder has bank.raw (32 kHz mono PCM16), cues.txt (start and length of every
sound but the music, in the order of Cue in sound.h) and music24.raw (24 kHz mono).
"""
import struct
import sys
from array import array
from pathlib import Path

STEPS = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
INDEX = [-1, -1, -1, -1, 2, 4, 6, 8]


def adpcm(samples):
    value = index = 0
    out = bytearray((len(samples) + 1) // 2)
    for i, sample in enumerate(samples):
        step, off, code = STEPS[index], sample - value, 0
        if off < 0:
            code, off = 8, -off
        more = step >> 3
        if off >= step:
            code, off, more = code | 4, off - step, more + step
        if off >= step >> 1:
            code, off, more = code | 2, off - (step >> 1), more + (step >> 1)
        if off >= step >> 2:
            code, more = code | 1, more + (step >> 2)
        value = max(-32768, min(32767, value - more if code & 8 else value + more))
        index = max(0, min(88, index + INDEX[code & 7]))
        out[i // 2] |= code << (4 if i & 1 else 0)
    return bytes(out)


def main():
    folder = Path(sys.argv[1])
    bank = array("h", (folder / "bank.raw").read_bytes())
    music = array("h", (folder / "music24.raw").read_bytes())[:round(83.2 * 24000)]  # Whole bars.
    parts = []
    for line in (folder / "cues.txt").read_text().split("\n"):
        if line.strip():
            start, count = map(int, line.split())
            part = bank[start:start + count]
            for i in range(min(200, count)):  # No click at the end.
                part[-1 - i] = part[-1 - i] * i // 200
            parts.append((part, 32000))
    parts.append((music, 24000))
    body, table, at = b"", b"", 8 + 12 * len(parts)
    for part, rate in parts:
        data = adpcm(part)
        table += struct.pack("<III", at + len(body), len(part), rate)
        body += data
    out = Path(__file__).resolve().parent.parent / "src/apps/hellyard/sounds.bin"
    out.write_bytes(b"KNAL" + struct.pack("<I", len(parts)) + table + body)
    print(len(parts), "sounds,", out.stat().st_size, "bytes")


if __name__ == "__main__":
    main()
