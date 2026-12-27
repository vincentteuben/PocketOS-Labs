#!/usr/bin/env python3
"""Build the native RIDDIM lab against the same immutable Core pin as RIZZISTA."""
import argparse
import concurrent.futures
import hashlib
import os
from pathlib import Path
import shutil
import subprocess

from build_koper import checkout, CORE_DIRS, CORE_PIN

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build/riddim"


def run(*args):
    subprocess.run([str(x) for x in args], cwd=ROOT, check=True)


def generate_bank():
    BUILD.mkdir(parents=True, exist_ok=True)
    run("node", ROOT / "tools/riddim_bank.cjs", BUILD / "fm_bank.h")


def compile_sources(compiler, flags, sources, directory, core):
    directory.mkdir(parents=True, exist_ok=True)

    def one(path):
        key = hashlib.sha1(str(path).encode()).hexdigest()[:10]
        target = directory / (path.stem + "-" + key + ".o")
        own = core not in path.parents
        # Core is read-only and pinned; use a flag-sensitive output directory.
        if own or not target.exists():
            run(compiler, *flags, *(["-Wall", "-Wextra", "-Werror"] if own else ["-w"]),
                "-c", path, "-o", target)
        return target

    with concurrent.futures.ThreadPoolExecutor(max_workers=min(6, os.cpu_count() or 1)) as pool:
        return list(pool.map(one, sources))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", choices=["dsp", "test", "web"])
    parser.add_argument("--core", type=Path, default=ROOT / "vendor/pocketos")
    parser.add_argument("--snapshot", type=Path,
                        help="local native testing only: read-only, independently verified source snapshot")
    args = parser.parse_args()
    generate_bank()

    if args.snapshot:
        if args.target == "web":
            raise SystemExit("Deploy builds require the pinned git checkout")
        core = args.snapshot.resolve() / "src"
        print("Native test snapshot:", core, "(verify against pin", CORE_PIN, "before use)")
    else:
        core = checkout(args.core.resolve()) / "src"

    compiler = os.environ.get("CXX", "c++")
    host = ROOT / "src/riddim_host"
    app = ROOT / "src/apps/riddim_live"
    flags = ["-std=c++17", "-O2", "-I", host, "-I", BUILD, "-isystem", core]

    if args.target in ("dsp", "test"):
        dsp = BUILD / "dsp-test"
        run(compiler, *flags, "-Wall", "-Wextra", "-Werror", ROOT / "tests/riddim_native_test.cpp", "-o", dsp)
        run(dsp)
        # Preserve the independently pinned V2 coverage and test the merged DSP/model.
        for name in ("bank", "contracts", "player", "preview", "project", "song_store", "synth", "unified", "examples"):
            stem = "riddim_v2_" + name
            target = BUILD / (stem + "-test")
            run(compiler, *flags, "-Wall", "-Wextra", "-Werror", "-pthread",
                ROOT / ("tests/" + stem + ".cpp"), "-o", target)
            run(target)
        if args.target == "dsp":
            return

    sources = sorted(p for directory in CORE_DIRS for p in (core / directory).rglob("*.cpp"))
    sources += [core / "apps/launcher/launcher.cpp", app / "app.cpp", host / "host.cpp"]

    if args.target == "test":
        objects = compile_sources(compiler, flags, sources + [ROOT / "tests/riddim_gui_test.cpp"],
                                  BUILD / ("snapshot-objects" if args.snapshot else "native-objects"), core)
        program = BUILD / "gui-test"
        run(compiler, *objects, "-lm", "-pthread", "-o", program)
        run(program)
        return

    # Browser exports run serially on one JS thread; use the V2 single-thread
    # publication path rather than native shared-memory atomics.
    web_flags = flags + ["-DPOCKETOS_WASM_AUDIO"]
    objects = compile_sources("em++", web_flags, sources + [host / "browser.cpp"], BUILD / "web-objects", core)
    web = BUILD / "web"
    web.mkdir(exist_ok=True)
    run("em++", "-O2", *objects, "--no-entry", "-sMODULARIZE=1", "-sEXPORT_NAME=createRiddim",
        "-sSINGLE_FILE=1", "-sENVIRONMENT=web", "-sALLOW_MEMORY_GROWTH=1",
        "-sINITIAL_MEMORY=33554432", "-sMAXIMUM_MEMORY=134217728", "-sSTACK_SIZE=1048576",
        "-sEXPORTED_RUNTIME_METHODS=['HEAPU8','HEAPU16','HEAP16']", "-lm", "-o", web / "engine.js")

    for path in (ROOT / "web/riddim-native").iterdir():
        if path.is_file():
            shutil.copyfile(path, web / path.name)
    shutil.copyfile(core.parent / "LICENSE", web / "Core-LICENSE.txt")
    shutil.copyfile(ROOT / "LICENSE", web / "LICENSE")
    print("RIDDIM native WASM:", web)


if __name__ == "__main__":
    main()
