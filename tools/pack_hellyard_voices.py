#!/usr/bin/env python3
"""Puts the voices of Banshee and Anvil behind the first 43 sounds of src/apps/hellyard/sounds.bin.

    pack_hellyard_voices.py <folder with b0.mp3 to b9.mp3, a0.mp3 to a9.mp3 and g.mp3> [a wav file to listen to]

b is Banshee, a is Anvil, in the order of Cue in sound.h; g has three short cries of Banshee.
Needs ffmpeg and numpy. Silence goes, and every line becomes about as loud as the first ones.
"""
import struct
import subprocess
import sys
import wave
from pathlib import Path

import numpy as np

from pack_hellyard_sounds import adpcm

RATE, FIRST, LOUD = 24000, 43, .32
CRIES = (.17, .62), (.96, 1.36), (5.52, 5.90)


def read(path):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-ac", "1", "-ar", str(RATE), "-f", "s16le", "-"], check=True, capture_output=True).stdout
    return np.frombuffer(raw, np.int16) / 32768


def level(a, part=480):
    return np.sqrt((a[:len(a) // part * part].reshape(-1, part) ** 2).mean(1))


def trim(a):
    e = level(a)
    loud = np.flatnonzero(e > e.max() * .035)
    return a[max(0, loud[0] * 480 - 240):(loud[-1] + 2) * 480]


def press(a, loud=LOUD):
    """Quiet parts come up, peaks go down: a line has to be heard over a minigun."""
    a = a - a.mean()
    for _ in range(3):
        e = level(a)
        a = a * loud / np.sqrt((e[e > e.max() * .1] ** 2).mean())
        slow = np.convolve(np.abs(a), np.hanning(961) / np.hanning(961).sum(), "same") + 1e-6
        a = a * np.minimum(1.6, (.18 / slow) ** .35)
        a = np.where(np.abs(a) < .6, a, np.sign(a) * (.6 + .34 * np.tanh((np.abs(a) - .6) / .34)))
    a[:72] *= np.linspace(0, 1, 72)
    a[-480:] *= np.linspace(1, 0, 480)
    return a


def main():
    folder, bank = Path(sys.argv[1]), Path(__file__).resolve().parent.parent / "src/apps/hellyard/sounds.bin"
    old = bank.read_bytes()
    parts = []
    for i in range(FIRST):
        at, count, rate = struct.unpack_from("<III", old, 8 + 12 * i)
        parts.append((old[at:at + (count + 1) // 2], count, rate))
    lines = [press(trim(read(folder / f"{who}{i}.mp3"))) for who in "ba" for i in range(10)]
    cries = read(folder / "g.mp3")
    fresh = lines + [press(cries[int(a * RATE):int(b * RATE)], .2) for a, b in CRIES]
    whole = [np.round(a * 32767).astype(np.int16) for a in fresh]
    parts += [(adpcm(a.tolist()), len(a), RATE) for a in whole]
    table, body, start = b"", b"", 8 + 12 * len(parts)
    for data, count, rate in parts:
        table += struct.pack("<III", start + len(body), count, rate)
        body += data
    bank.write_bytes(b"KNAL" + struct.pack("<I", len(parts)) + table + body)
    print(len(parts), "sounds,", bank.stat().st_size, "bytes;", ", ".join(f"{len(a) / RATE:.1f}" for a in whole), "seconds")
    if len(sys.argv) > 2:
        with wave.open(sys.argv[2], "wb") as out:
            out.setparams((1, 2, RATE, 0, "NONE", ""))
            for a in whole:
                out.writeframes(a.tobytes() + bytes(RATE))


if __name__ == "__main__":
    main()
