#!/usr/bin/env python3
"""Build PocketOS with the unmodified Intenseflow (Wolfenstein 3D) engine for the browser."""
from pathlib import Path
import concurrent.futures
import hashlib
import zipfile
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

    output, objdir = ROOT / "build/wolf", ROOT / "build/wolf-objects"
    # Do not let a previous local build leave a game archive in the distribution.
    shutil.rmtree(output, ignore_errors=True)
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
    # Corresponding code, headers, notices and build scripts only; no game data.
    code = {".c", ".h", ".cpp", ".hpp", ".cc", ".inc", ".s", ".asm", ".cmake", ".in", ".txt", ".md", ".py", ".js", ".css", ".html", ".json", ".sh", ".svg", ".ttf"}
    with zipfile.ZipFile(output / "source.zip", "w", zipfile.ZIP_DEFLATED) as archive:
        for folder, prefix in ((core_src, "PocketOS/src"), (engine / "src", "Intenseflow/src"), (sdl / "include", "SDL/include"),
                               (blast, "blast"), (ROOT / "src/wolf", "PocketOS-Labs/src/wolf"), (ROOT / "web/wolf", "PocketOS-Labs/web/wolf"),
                               (ROOT / "tests/wolf", "PocketOS-Labs/tests/wolf")):
            for path in folder.rglob("*"):
                if path.is_file() and path.suffix.lower() in code:
                    archive.write(path, f"{prefix}/{path.relative_to(folder)}")
        for path, dest in ((core / "LICENSE", "PocketOS/LICENSE"), (engine / "CMakeLists.txt", "Intenseflow/CMakeLists.txt"),
                           (engine / "COPYING", "Intenseflow/COPYING"), (engine / "LICENSE", "Intenseflow/LICENSE"),
                           (sdl / "LICENSE.txt", "SDL/LICENSE.txt"),
                           (ROOT / "src/web/pocket_os_settings.h", "PocketOS-Labs/src/web/pocket_os_settings.h"),
                           (ROOT / "src/runtime/boot_identity.h", "PocketOS-Labs/src/runtime/boot_identity.h"),
                           (ROOT / "src/runtime/euid.h", "PocketOS-Labs/src/runtime/euid.h"),
                           (ROOT / "tools/build_wolf.py", "PocketOS-Labs/tools/build_wolf.py"),
                           (ROOT / "tools/build_web.py", "PocketOS-Labs/tools/build_web.py"),
                           (ROOT / "tools/shareware.py", "PocketOS-Labs/tools/shareware.py"),
                           (ROOT / "web/style.css", "PocketOS-Labs/web/style.css"),
                           (ROOT / "licenses/GPL-2.0.txt", "PocketOS-Labs/licenses/GPL-2.0.txt"),
                           (ROOT / "assets/wolf3d-shareware/NOTICE.md", "PocketOS-Labs/assets/wolf3d-shareware/NOTICE.md")):
            if path.is_file(): archive.write(path, dest)
    print("Wolfenstein target:", output)


if __name__ == "__main__":
    main()
