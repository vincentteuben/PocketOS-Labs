#!/usr/bin/env python3
"""Builds CASIBARI with the pinned, unchanged PocketOS Core.

    build_casibari.py test      the contract, every field, and the app without a window
    build_casibari.py solve     finds the walks through the fields again
    build_casibari.py design    draws src/apps/casibari/design.svg, the graphic contract
    build_casibari.py web       build/casibari/web, needs Emscripten 3.1.74
"""
import argparse
import os
from pathlib import Path
import shutil

from build_koper import checkout, CORE_DIRS
from build_riddim import compile_sources, run

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build/casibari"
APP = ROOT / "src/apps/casibari"
HOST = ROOT / "src/casibari_host"
STRICT = ["-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror"]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("target", choices=["test", "solve", "design", "web"])
    target = parser.parse_args().target
    compiler = os.environ.get("CXX", "c++")
    BUILD.mkdir(parents=True, exist_ok=True)

    if target == "solve":
        run(compiler, *STRICT, ROOT / "tests/casibari/solver.cpp", APP / "rules.cpp", "-pthread", "-o", BUILD / "solver")
        run(BUILD / "solver", ROOT / "tests/casibari/solutions.h", "4")
        return

    if target in ("test", "design"):
        # In a test the drawing on disk has to be the one the rules give.
        drawing = APP / "design.svg" if target == "design" else BUILD / "design.svg"
        run(compiler, *STRICT, ROOT / "tests/casibari/design.cpp", APP / "rules.cpp", "-o", BUILD / "design")
        run(BUILD / "design", drawing)
        if target == "design":
            return
        if drawing.read_bytes() != (APP / "design.svg").read_bytes():
            raise SystemExit("design.svg is out of date: run python3 tools/build_casibari.py design")

    if target == "test":
        run(compiler, *STRICT, "-pedantic", ROOT / "tests/casibari_test.cpp", APP / "rules.cpp", "-o", BUILD / "contract-test")
        run(BUILD / "contract-test")

    core = checkout(ROOT / "vendor/pocketos") / "src"
    sources = sorted(p for directory in CORE_DIRS for p in (core / directory).rglob("*.cpp"))
    sources += [core / "apps/launcher/launcher.cpp", *sorted(APP.glob("*.cpp")), HOST / "host.cpp"]
    flags = ["-std=c++17", "-O2", "-I", HOST, "-isystem", core]

    if target == "test":
        objects = compile_sources(compiler, flags, sources + [ROOT / "tests/casibari_app_test.cpp"], BUILD / "native-objects", core)
        run(compiler, *objects, "-lm", "-pthread", "-o", BUILD / "app-test")
        run(BUILD / "app-test", BUILD)
        return

    web = BUILD / "web"
    shutil.rmtree(web, ignore_errors=True)
    shutil.copytree(ROOT / "web/casibari", web)
    objects = compile_sources("em++", flags, sources + [HOST / "browser.cpp"], BUILD / "web-objects", core)
    run("em++", "-O2", *objects, "--no-entry", "-sMODULARIZE=1", "-sEXPORT_NAME=createCasibari", "-sSINGLE_FILE=1",
        "-sENVIRONMENT=web", "-sALLOW_MEMORY_GROWTH=1", "-sINITIAL_MEMORY=33554432", "-sMAXIMUM_MEMORY=134217728",
        "-sSTACK_SIZE=1048576", "-sEXPORTED_RUNTIME_METHODS=['HEAPU8','HEAPU16','HEAP16']", "-lm", "-o", web / "engine.js")

    # The same PCM adapter as RIDDIM.
    shutil.copyfile(ROOT / "web/riddim-native/pcm-direct.js", web / "pcm-direct.js")
    shutil.copyfile(ROOT / "web/arcade-controls.js", web / "arcade-controls.js")
    shutil.copyfile(core.parent / "LICENSE", web / "Core-LICENSE.txt")
    shutil.copyfile(ROOT / "LICENSE", web / "LICENSE.txt")
    print("CASIBARI:", web)


if __name__ == "__main__":
    main()
