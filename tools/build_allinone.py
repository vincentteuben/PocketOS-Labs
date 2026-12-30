#!/usr/bin/env python3
"""One pinned PocketOS Core and all native Labs apps; external engine clients are not Core hosts."""
import argparse
import concurrent.futures
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import zipfile
from build_koper import checkout, CORE_DIRS, CORE_PIN, example_header
from build_hellyard import banks as hellyard_banks, BUILD as HELLYARD_BUILD

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build/allinone"
HOST = ROOT / "src/allinone"
APPS = ("casibari", "gravitom", "hekta", "koper", "riddim_live", "yuana", "hellyard", "raith_arcade")


def run(*args):
    subprocess.run([str(x) for x in args], cwd=ROOT, check=True)


def compile_sources(compiler, flags, sources, directory, core):
    directory.mkdir(parents=True, exist_ok=True)

    def compile_one(path):
        name = path.stem + "-" + hashlib.sha1(str(path).encode()).hexdigest()[:10] + ".o"
        dest = directory / name
        own = core not in path.parents
        # All files in the exact pinned Core share this immutable settings ABI.
        if own or not dest.exists() or dest.stat().st_mtime < (HOST / "pocket_os_settings.h").stat().st_mtime:
            run(compiler, *flags, *(["-Wall", "-Wextra", "-Werror"] if own else ["-w"]), "-c", path, "-o", dest)
        return dest

    with concurrent.futures.ThreadPoolExecutor(max_workers=min(6, os.cpu_count() or 1)) as pool:
        return list(pool.map(compile_one, sources))


def package_source( core, dest ):
    # Only the native linked Core and our app/frontend sources; external game
    # modules have their own corresponding-source archives. No WAD/ZIP/music
    # or commercial game data enters this archive.
    entries = {}

    def add( path, name ):
        if path.is_file() and not path.is_symlink():
            entries[name] = path.read_bytes()

    def tree( directory, prefix ):
        for path in sorted( directory.rglob("*") ):
            if path.suffix.lower() not in (".wad", ".zip", ".wav", ".mp3", ".ogg", ".mid", ".pyc"):
                add( path, prefix + "/" + path.relative_to(directory).as_posix() )

    for app in APPS:
        tree(ROOT / "src/apps" / app, "src/apps/" + app)
    tree(HOST, "src/allinone")
    tree(ROOT / "web/allinone", "web/allinone")
    tree(ROOT / "web/hellyard", "web/hellyard")
    tree(ROOT / "examples/koper", "examples/koper")
    tree(ROOT / "tests/allinone", "tests/allinone")
    for name in ("LICENSE", "NOTICE.md", "tools/build_allinone.py", "tools/build_koper.py", "tools/build_hellyard.py", "tools/build_yuana.py", "tools/riddim_bank.cjs",
                 "web/audio.js", "web/riddim/app.js", "web/riddim-native/pcm-direct.js",
                 "src/runtime/euid.h", "src/runtime/boot_identity.h"):
        add(ROOT / name, name)
    for name in ("example.h", "fm_bank.h"):
        add(BUILD / name, "generated/" + name)
    for directory in (*CORE_DIRS, "pocketos", "abi", "apps/launcher"):
        tree(core / directory, "core/src/" + directory)
    for path in sorted((core / "apps").glob("*.h")):
        add(path, "core/src/apps/" + path.name)
    for name in ("apps/alarm/runtime.h", "apps/todo/runtime.h"):
        add(core / name, "core/src/" + name)
    for name in ("LICENSE", "NOTICE", "license/ATTRIBUTION.md", "design/FONT.md", "design/FONT-LICENSE.txt"):
        add(core.parent / name, "core/" + name)
    entries["CORE_PIN.txt"] = (CORE_PIN + "\n").encode()
    entries["README-source.txt"] = ("PocketOS Labs ALL IN ONE native corresponding source.\n"
        "Build with Python3, Node, C++17 and Emscripten 3.1.74.\n"
        "Run: python3 tools/build_allinone.py web\n"
        "The build retrieves an exact clean PocketOS git checkout at CORE_PIN; the linked Core source snapshot is in core/.\n"
        "No third-party game content or original WAD/ZIP data is included. External guest engines have separate source notices.\n").encode()
    with zipfile.ZipFile(dest / "source.zip", "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in sorted(entries.items()):
            info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
            info.external_attr = 0o100644 << 16
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    (dest / "CORE_PIN.txt").write_text(CORE_PIN + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", choices=["test", "web"])
    parser.add_argument("--core", type=Path, default=BUILD / "core")
    args = parser.parse_args()
    core = checkout(args.core.resolve()) / "src"
    BUILD.mkdir(parents=True, exist_ok=True)
    example_header(BUILD / "example.h")
    run("node", ROOT / "tools/riddim_bank.cjs", BUILD / "fm_bank.h")
    sources = sorted(p for directory in CORE_DIRS for p in (core / directory).rglob("*.cpp"))
    sources += [core / "apps/launcher/launcher.cpp"]
    sources += [p for app in APPS for p in sorted((ROOT / "src/apps" / app).glob("*.cpp"))]
    HELLYARD_BUILD.mkdir(parents=True, exist_ok=True)
    sources += hellyard_banks()
    sources += [HOST / "host.cpp"]
    flags = ["-std=c++17", "-O2", "-DPOCKETOS_LABS_ALLINONE", "-I", HOST, "-I", BUILD, "-isystem", core]
    web = args.target == "web"
    compiler = "em++" if web else os.environ.get("CXX", "c++")
    if web:
        flags += ["-DPOCKETOS_WASM_AUDIO"]
    else:
        sources += [ROOT / "tests/allinone/native.cpp"]
    # Flag/settings-sensitive cache; local FAST reruns do not rebuild unchanged Core.
    config = hashlib.sha256(("\n".join(map(str, flags)) + (HOST / "pocket_os_settings.h").read_text()).encode()).hexdigest()[:12]
    objects = compile_sources(compiler, flags, sources, BUILD / (("web" if web else "native") + "-objects-" + config), core)
    if not web:
        dest = BUILD / "native-test"
        run(compiler, *objects, "-pthread", "-lm", "-o", dest)
        run(dest)
        return
    dest = BUILD / "web"
    dest.mkdir(exist_ok=True)
    run(compiler, "-O2", *objects, "--no-entry", "-sMODULARIZE=1", "-sEXPORT_NAME=createAllInOne",
        "-sSINGLE_FILE=1", "-sENVIRONMENT=web", "-sALLOW_MEMORY_GROWTH=1",
        "-sINITIAL_MEMORY=67108864", "-sMAXIMUM_MEMORY=536870912", "-sSTACK_SIZE=2097152",
        "-sEXPORTED_FUNCTIONS=['_malloc','_free']", "-sEXPORTED_RUNTIME_METHODS=['HEAPU8','HEAPU16','HEAP16','UTF8ToString','stringToUTF8','lengthBytesUTF8']",
        "-lm", "-o", dest / "engine.js")
    for path in (ROOT / "web/allinone").iterdir():
        if path.is_file(): shutil.copyfile(path, dest / path.name)
    shutil.copyfile(ROOT / "web/riddim-native/pcm-direct.js", dest / "pcm-direct.js")
    hellyard_assets = dest / "hellyard-assets"
    hellyard_assets.mkdir(exist_ok=True)
    for path in (ROOT / "web/hellyard").glob("*.webp"):
        shutil.copyfile(path, hellyard_assets / path.name)
    for name in ("link.js", "meet.js"):
        shutil.copyfile(ROOT / "web/hellyard" / name, hellyard_assets / name)
    for name in ("LICENSE", "NOTICE.md"):
        shutil.copyfile(ROOT / name, dest / name)
    shutil.copyfile(core.parent / "LICENSE", dest / "Core-LICENSE.txt")
    package_source(core, dest)
    print("ALL IN ONE browser:", dest / "index.html")


if __name__ == "__main__":
    main()
