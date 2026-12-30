#!/usr/bin/env python3
"""Exercise the actual Android launcher and native DOOM process using the
already present, operator-supplied Labs IWAD. Not included in the APK."""
import re
import subprocess as sp
import time

PACKAGE = "org.pocketos.labs.nativeapp"

def adb(*args):
    return sp.check_output(["adb", *args], text=True)

def logs():
    return adb("logcat", "-d", "-s", "PocketOSLabsNative")

def wait(pattern, timeout=60):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        line = re.findall(pattern, logs())
        if line:
            return line[-1]
        time.sleep(1)
    raise RuntimeError("Missing Android smoke evidence: " + pattern)

# The checkout already contains the user's shareware fixture. Keep it private.
with open("assets/doom-shareware/DOOM1.WAD", "rb") as wad:
    sp.run(["adb", "shell", f"run-as {PACKAGE} sh -c 'mkdir -p files && cat > files/doom.iwad'"], stdin=wad, check=True)

x, y, page, px, py = map(int, wait(r"GUEST TILE DOOM (-?\d+) (-?\d+) (-?\d+) (-?\d+) (-?\d+)"))
left, top, width, height = map(float, wait(r"VIEW ([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+)"))
assert width > 0 and height > 0 and x >= 0 and y >= 0 and page >= 0

def tap(x, y):
    adb("shell", "input", "tap", str(round(left + x*width/1280)), str(round(top + y*height/720)))

if page > 0:
    assert px > 0 and py > 0
    tap(px, py)
    time.sleep(1)
tap(x, y)
wait(r"APP DOOM")
wait(r"GUEST FRAME 1 320x200")
# Leave the game and confirm that the Core survived the guest.
adb("logcat", "-c")
adb("shell", "input", "keyevent", "4")
wait(r"APP LAUNCHER")
assert PACKAGE in adb("shell", "ps", "-A")
print("PASS Android native DOOM frame, Silk launcher round trip")
# Remove the fixture from the emulator sandbox; never upload game data.
adb("shell", "run-as", PACKAGE, "rm", "-f", "files/doom.iwad")
