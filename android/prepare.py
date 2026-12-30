#!/usr/bin/env python3
"""Generate the exact ALL IN ONE native source manifest for Android NDK."""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from build_allinone import APPS, CORE_DIRS, checkout, example_header, run, hellyard_banks, HELLYARD_BUILD

OUT = ROOT / "build/android-native"
core = checkout(OUT / "core") / "src"
OUT.mkdir(parents=True, exist_ok=True)
example_header(OUT / "example.h")
run("node", ROOT / "tools/riddim_bank.cjs", OUT / "fm_bank.h")
HELLYARD_BUILD.mkdir(parents=True, exist_ok=True)

sources = sorted(p for directory in CORE_DIRS for p in (core / directory).rglob("*.cpp"))
sources += [core / "apps/launcher/launcher.cpp"]
sources += [p for app in APPS for p in sorted((ROOT / "src/apps" / app).glob("*.cpp"))]
sources += hellyard_banks()
sources += [ROOT / "src/allinone/host.cpp"]
if not sources or not all(p.is_file() for p in sources):
    raise SystemExit("Missing pinned source")
# CMake gets an exact enumerated source manifest, never third-party generated web code.
(OUT / "sources.cmake").write_text(
    'set(CORE_SRC "' + core.as_posix() + '")\nset(LABS_SOURCES\n'
    + ''.join('    "' + p.as_posix() + '"\n' for p in sources) + ')\n'
)
print("Android native source manifest:", len(sources), "translation units")
sys.path.insert(0, str(ROOT / "android/native"))
from guest_sources import prepare_guests
prepare_guests(ROOT, OUT)

# Prepare the native CPU-only FENIX engine; independent source tree.
run(sys.executable, ROOT / "android/fenix/prepare.py")
