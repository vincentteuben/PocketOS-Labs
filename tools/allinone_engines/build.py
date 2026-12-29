#!/usr/bin/env python3
"""Engine-only WASM modules, independent of the pinned PocketOS Core/Silk."""
from pathlib import Path
import argparse
import concurrent.futures
import hashlib
import os
import re
import shutil
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from build_web import ENGINE_PIN as DOOM_PIN, checkout, run
from build_wolf import ENGINE_PIN as WOLF_PIN, SDL_PIN, BLAST, engine_sources

EXTENSIONS = {".c", ".h", ".cpp", ".hpp", ".cc", ".inc", ".s", ".asm", ".cmake", ".in", ".txt", ".md", ".py", ".js"}


def compile_sources(jobs, folder):
    folder.mkdir(parents=True, exist_ok=True)

    def compile_one(item):
        i, (path, flags) = item
        target = folder / f"{i:03d}-{path.stem}.o"
        tool = ["emcc", "-std=gnu99"] if path.suffix == ".c" else ["em++", "-std=c++17"]
        run(*tool, "-O2", *flags, "-c", str(path), "-o", str(target))
        return str(target)

    with concurrent.futures.ThreadPoolExecutor(max_workers=min(6, os.cpu_count() or 1)) as pool:
        return list(pool.map(compile_one, enumerate(jobs)))


def link(objects, target, factory, extra):
    run("em++", "-O2", *objects, "--no-entry", "-sMODULARIZE=1", f"-sEXPORT_NAME={factory}",
        "-sENVIRONMENT=web", "-sALLOW_MEMORY_GROWTH=1", "-sINITIAL_MEMORY=67108864",
        "-sMAXIMUM_MEMORY=268435456", "-sASYNCIFY=1", "-sASYNCIFY_STACK_SIZE=65536",
        "-sFORCE_FILESYSTEM=1", "-sEXPORTED_FUNCTIONS=['_malloc','_free']", *extra, "-o", str(target))


def doom(output):
    engine = checkout(ROOT / "vendor/doomgeneric", "https://github.com/ozkl/doomgeneric.git", DOOM_PIN)
    src = engine / "doomgeneric"
    flags = ["-w", "-DDOOMGENERIC_RESX=320", "-DDOOMGENERIC_RESY=200", "-DNORMALUNIX", "-DLINUX",
             "-D_DEFAULT_SOURCE", "-fno-common", "-I", str(src)]
    names = re.search(r"^SRC_DOOM\s*=\s*(.+)$", (src / "Makefile").read_text(), re.M).group(1).split()
    files = [src / name.replace(".o", ".c") for name in names if name not in ("doomgeneric_xlib.o", "i_sound.o")]
    files += [ROOT / "src/web/web_sound.c", ROOT / "src/allinone_engines/doom.cpp"]
    objects = compile_sources([(p, flags) for p in files], ROOT / "build/allinone-engines/doom")
    link(objects, output / "doom.js", "createAllInOneDoom", ["-lm", "-sEXPORTED_RUNTIME_METHODS=['FS','ccall','HEAPU16']"])
    return [(src, "doomgeneric/doomgeneric"), (ROOT / "src/web/web_sound.c", "PocketOS-Labs/src/web/web_sound.c"),
            (engine / "LICENSE", "doomgeneric/LICENSE")]


def wolf(output):
    engine = checkout(ROOT / "vendor/intenseflow", "https://github.com/fabiangreffrath/wolf4sdl.git", WOLF_PIN)
    sdl = checkout(ROOT / "vendor/sdl3", "https://github.com/libsdl-org/SDL.git", SDL_PIN)
    blast = ROOT / "src/wolf/blast"
    for name, digest in BLAST.items():
        if hashlib.sha256((blast / name).read_bytes()).hexdigest() != digest:
            raise SystemExit(f"Not the pinned source: {blast / name}")
    sdl_flags = ["-I", str(sdl / "include")]
    flags = ["-w", "-DSDL_MAIN_HANDLED", "-Dexit=wolf_exit",
             '-DPROJECT_NAME="Intenseflow"', '-DPROJECT_VERSION="2026.12.14"',
             '-DPROJECT_STRING="Intenseflow 2026.12.14"', '-DPROJECT_LOWERNAME="intenseflow"',
             "-DARTSEXTERN", "-DDEBUGKEYS", "-DDEMOSEXTERN", "-DPLAYDEMOLIKEORIGINAL", *sdl_flags,
             "-I", str(engine / "src"), "-I", str(engine / "src/opl3"), "-I", str(ROOT / "src/wolf")]
    jobs = [(p, flags + (["-Dmain=wolf_engine_main"] if p.name == "wl_main.cpp" else [])) for p in engine_sources(engine)]
    jobs += [(ROOT / "src/wolf/engine_glue.cpp", flags), (ROOT / "src/wolf/sdl_shim.cpp", sdl_flags),
             (ROOT / "src/wolf/unpack.cpp", ["-I", str(blast)]), (blast / "blast.c", ["-I", str(blast)]),
             (ROOT / "src/allinone_engines/wolf.cpp", [*sdl_flags, "-I", str(ROOT / "src/wolf")])]
    objects = compile_sources(jobs, ROOT / "build/allinone-engines/wolf")
    link(objects, output / "wolf.js", "createAllInOneWolf", ["-lidbfs.js", "-sEXPORTED_RUNTIME_METHODS=['FS','IDBFS','HEAPU8','HEAP16','HEAPU16','HEAP32']"])
    return [(engine / "src", "Intenseflow/src"), (engine / "CMakeLists.txt", "Intenseflow/CMakeLists.txt"),
            (engine / "COPYING", "Intenseflow/COPYING"), (engine / "LICENSE", "Intenseflow/LICENSE"),
            (sdl / "include", "SDL/include"), (sdl / "LICENSE.txt", "SDL/LICENSE.txt"),
            (ROOT / "src/wolf", "PocketOS-Labs/src/wolf")]


def source_archive(output, sources):
    sources += [(ROOT / "src/allinone_engines", "PocketOS-Labs/src/allinone_engines"),
                (ROOT / "tools/allinone_engines", "PocketOS-Labs/tools/allinone_engines"),
                (ROOT / "tools/build_web.py", "PocketOS-Labs/tools/build_web.py"),
                (ROOT / "tools/build_wolf.py", "PocketOS-Labs/tools/build_wolf.py"),
                (ROOT / "tools/shareware.py", "PocketOS-Labs/tools/shareware.py"),
                (ROOT / "licenses/GPL-2.0.txt", "PocketOS-Labs/licenses/GPL-2.0.txt"),
                (ROOT / "web/allinone/doom_wolf.js", "PocketOS-Labs/web/allinone/doom_wolf.js"),
                (ROOT / "web/audio.js", "PocketOS-Labs/web/audio.js")]
    with zipfile.ZipFile(output / "classic-source.zip", "w", zipfile.ZIP_DEFLATED) as archive:
        for path, dest in sources:
            if path.is_file():
                archive.write(path, dest)
            elif path.is_dir():
                for child in path.rglob("*"):
                    if child.is_file() and (child.suffix.lower() in EXTENSIONS or child.name == "Makefile"):
                        archive.write(child, f"{dest}/{child.relative_to(path)}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = args.output.resolve()
    if output.name != "engines":
        raise SystemExit("Specify a dedicated engines output directory")
    output.mkdir(parents=True, exist_ok=True)
    sources = doom(output) + wolf(output)
    source_archive(output, sources)
    shutil.copyfile(ROOT / "web/audio.js", output / "doom-audio.js")
    shutil.copyfile(ROOT / "licenses/GPL-2.0.txt", output / "GPL-2.0.txt")
    print("Engine-only modules:", output)


if __name__ == "__main__":
    main()
