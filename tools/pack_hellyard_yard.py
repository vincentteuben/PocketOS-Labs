#!/usr/bin/env python3
"""The painted yard of HELLYARD as one picture, so that a browser does not have to paint it.

Run this again when the arena or its paint changes; the browser test tells when that was
forgotten. Needs Pillow and a C++ compiler:

    CXX=clang++ python tools/pack_hellyard_yard.py
"""
import array
import os
import subprocess
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build/hellyard"
APP = ROOT / "src/apps/hellyard"
WIDE = 2048

BUILD.mkdir(parents=True, exist_ok=True)
program, raw = BUILD / "yard.exe", BUILD / "yard.bin"
subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-O2", "-I", str(ROOT / "src/hellyard_host"), "-isystem", str(ROOT / "vendor/pocketos/src"),
                str(ROOT / "tools/hellyard_yard.cpp"), *(str(APP / f"{name}.cpp") for name in ("canvas", "arena", "rules")), "-o", str(program)], check=True)
subprocess.run([str(program), str(raw)], check=True)
pixels = array.array("H", raw.read_bytes())
colours = bytearray()
for v in pixels:
    r, g, b = v >> 11, v >> 5 & 63, v & 31
    colours += bytes((r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2))
picture = Image.frombytes("RGB", (WIDE, len(pixels) // WIDE), bytes(colours))
picture.save(ROOT / "web/hellyard/yard.webp", quality=88, method=6)
print("web/hellyard/yard.webp:", (ROOT / "web/hellyard/yard.webp").stat().st_size, "bytes")
