#!/usr/bin/env python3
"""Build PocketOS with the unmodified Intenseflow (Wolfenstein 3D) engine for the browser."""
from pathlib import Path
import concurrent.futures
import hashlib
import json
import os
import shutil
import urllib.request

from build_web import CORE_PIN, ROOT, checkout, run

ENGINE_PIN = "93b9a74b4a89d80222dbaa91d446e42ae3c3c6f8"
SDL_PIN = "d41fef40d74ecd63378130b8f820f2c8a24809c8"
BLAST_URL = "https://raw.githubusercontent.com/madler/zlib/v1.3.1/contrib/blast/"
BLAST = {
    "blast.c": "1ab3e479d342bfc144167b808fb00142264bc50f24a110ca88cc774e351c218e",
    "blast.h": "9c1c422b76311d4cb06863ffc056668b6240f3dd998bc02e89ee590d482bfdc2"}
SHAREWARE = ROOT / "assets/wolf3d-shareware/1wolf14.zip"
SHAREWARE_SHA256 = "cb2a2ef7ecef14152c65ff93cc3b84fbd3e8eb0c5c1de41a6fc8cdef559451a8"


def engine_sources(engine):
    """The source list and defines of the engine's own CMakeLists.txt defaults."""
    text = (engine / "CMakeLists.txt").read_text()
    names = text.split("set(SRCS", 1)[1].split(")", 1)[0].split()
    return [engine / "src" / name for name in names]


def fetch(url, target, sha256):
    if not target.exists():
        target.parent.mkdir(parents=True, exist_ok=True)
        with urllib.request.urlopen(url) as response:
            target.write_bytes(response.read())
    if hashlib.sha256(target.read_bytes()).hexdigest() != sha256:
        raise SystemExit(f"Not the pinned file: {target}")


def main():
    vendor = ROOT / "vendor"
    core = checkout(vendor / "pocketos", "https://github.com/vincentteuben/PocketOS.git", CORE_PIN)
    engine = checkout(vendor / "intenseflow", "https://github.com/fabiangreffrath/wolf4sdl.git", ENGINE_PIN)
    sdl = checkout(vendor / "sdl3", "https://github.com/libsdl-org/SDL.git", SDL_PIN)
    blast = vendor / "blast"
    for name, sha256 in BLAST.items():
        fetch(BLAST_URL + name, blast / name, sha256)
    if not SHAREWARE.exists():
        raise SystemExit(f"Put the original shareware archive at {SHAREWARE}, see NOTICE.md beside it")
    fetch("", SHAREWARE, SHAREWARE_SHA256)

    output, objdir = ROOT / "build/wolf", ROOT / "build/wolf-objects"
    output.mkdir(parents=True, exist_ok=True)
    objdir.mkdir(parents=True, exist_ok=True)

    core_src = core / "src"
    dirs = ["core", "drivers", "services", "resources", "graphics", "runtime", "vm", "silk"]
    host = sorted(p for d in dirs for p in (core_src / d).rglob("*.cpp"))
    host += [core_src / "apps" / n / (n + ".cpp") for n in ("launcher", "hello_world", "fountain", "theme")]
    host += [ROOT / "src/wolf/browser.cpp"]
    host_flags = ["-I", str(ROOT / "src/web"), "-I", str(core_src)]

    engine_flags = ["-w", "-DSDL_MAIN_HANDLED", "-Dexit=wolf_exit",
                    '-DPROJECT_NAME="Intenseflow"', '-DPROJECT_VERSION="2026.12.14"',
                    '-DPROJECT_STRING="Intenseflow 2026.12.14"', '-DPROJECT_LOWERNAME="intenseflow"',
                    "-DARTSEXTERN", "-DDEBUGKEYS", "-DDEMOSEXTERN", "-DPLAYDEMOLIKEORIGINAL",
                    "-I", str(sdl / "include"), "-I", str(engine / "src"), "-I", str(engine / "src/opl3"),
                    "-I", str(ROOT / "src/wolf")]

    jobs = [(p, host_flags) for p in host]
    for p in engine_sources(engine):
        jobs.append((p, engine_flags + (["-Dmain=wolf_engine_main"] if p.name == "wl_main.cpp" else [])))
    jobs += [(ROOT / "src/wolf/engine_glue.cpp", engine_flags),
             (ROOT / "src/wolf/sdl_shim.cpp", ["-I", str(sdl / "include")]),
             (ROOT / "src/wolf/unpack.cpp", ["-I", str(blast)]),
             (blast / "blast.c", ["-I", str(blast)])]

    def compile_source(item):
        i, (path, flags) = item
        target = objdir / f"{i:03d}-{path.stem}.o"
        if target.exists() and vendor in path.parents and os.environ.get("WOLF_REUSE"):
            return str(target)
        tool = ["emcc", "-std=gnu99"] if path.suffix == ".c" else ["em++", "-std=c++17"]
        run(*tool, "-O2", *flags, "-c", str(path), "-o", str(target))
        return str(target)

    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 1) as pool:
        objects = list(pool.map(compile_source, enumerate(jobs)))

    run("em++", "-O2", *objects, "--no-entry", "-lidbfs.js",
        "-sMODULARIZE=1", "-sEXPORT_NAME=createWolfLab", "-sSINGLE_FILE=1", "-sENVIRONMENT=web",
        "-sALLOW_MEMORY_GROWTH=1", "-sINITIAL_MEMORY=67108864", "-sMAXIMUM_MEMORY=268435456",
        "-sASYNCIFY=1", "-sFORCE_FILESYSTEM=1", "-sEXPORTED_FUNCTIONS=['_malloc','_free']",
        "-sEXPORTED_RUNTIME_METHODS=['FS','IDBFS','HEAPU8','HEAPU16','HEAP16','HEAP32']", "-o", str(output / "engine.js"))

    for name in ("index.html", "app.js", "sound.js"):
        shutil.copyfile(ROOT / "web/wolf" / name, output / name)
    shutil.copyfile(ROOT / "web/style.css", output / "style.css")
    shutil.copyfile(ROOT / "licenses/GPL-2.0.txt", output / "GPL-2.0.txt")
    shutil.copyfile(ROOT / "assets/wolf3d-shareware/NOTICE.md", output / "NOTICE.txt")
    (output / "demo").mkdir(exist_ok=True)
    shutil.copyfile(SHAREWARE, output / "demo/1wolf14.zip")
    (output / "shareware.json").write_text(json.dumps(
        {"path": "demo/1wolf14.zip", "bytes": SHAREWARE.stat().st_size, "sha256": SHAREWARE_SHA256}, indent=2) + "\n")
    print("Wolfenstein target:", output)


if __name__ == "__main__":
    main()
