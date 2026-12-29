#!/usr/bin/env python3
"""Build native HEKTA FAST and the browser RAITH-style RGB565 host."""
import argparse
import os
from pathlib import Path
import subprocess
import shutil
import concurrent.futures
import hashlib
from build_koper import checkout, CORE_DIRS
from hekta_crown import generate

ROOT=Path(__file__).resolve().parents[1]
APP=ROOT/"src/apps/hekta"
HOST=ROOT/"src/hekta_host"
BUILD=ROOT/"build/hekta"

def run(*args):
    subprocess.run([str(x) for x in args],check=True,cwd=ROOT)

def build(core, target):
    BUILD.mkdir(parents=True,exist_ok=True)
    # Exact approved source, no raster image is compiled into HEKTA.
    if (APP/"crown.svg").read_bytes() != (core.parent/"design/PocketOS_crown.svg").read_bytes():
        raise SystemExit("Crown differs from the original pinned SVG")
    if (APP/"crown_paths.h").read_text()!=generate((APP/"crown.svg").read_text()):
        raise SystemExit("Regenerate the checked-in crown curve commands")
    flags=["-std=c++17","-O2","-I",HOST,"-I",core]
    compiler=os.environ.get("CXX","c++") if target!="web" else "em++"

    if target=="fast":
        sources=[ROOT/"tests/hekta/fast.cpp",APP/"render.cpp",APP/"studio_render.cpp",
                 core/"graphics/fenix/fenix3d.cpp",core/"graphics/rasta/src/rasta.cpp",
                 core/"graphics/kehmra/src/kehmra.cpp"]
        run(compiler,*flags,"-Wall","-Wextra","-Werror",*sources,"-o",BUILD/"fast")
        run(BUILD/"fast")
        run(compiler,*flags,"-Wall","-Wextra","-Werror",ROOT/"tests/hekta/falcon.cpp",
            core/"graphics/fenix/fenix3d.cpp","-o",BUILD/"falcon-fast")
        run(BUILD/"falcon-fast")
        return

    sources=sorted(p for d in CORE_DIRS for p in (core/d).rglob("*.cpp"))
    sources += [core/"apps/launcher/launcher.cpp",APP/"render.cpp",APP/"studio_render.cpp",APP/"studio.cpp",APP/"hekta.cpp",HOST/"host.cpp"]
    sources += [HOST/"browser.cpp" if target=="web" else ROOT/"tests/hekta/host_test.cpp"]
    objdir=BUILD/("web-objects" if target=="web" else "native-objects")
    objdir.mkdir(exist_ok=True)
    def compile_one(path):
        dest=objdir/(path.stem+"-"+hashlib.sha1(str(path).encode()).hexdigest()[:10]+".o")
        own=ROOT in path.parents and core not in path.parents
        # Core is pinned; compile every source to keep build deterministic.
        run(compiler,*flags,* (["-Wall","-Wextra","-Werror"] if own else ["-w"]),"-c",path,"-o",dest)
        return dest
    with concurrent.futures.ThreadPoolExecutor(max_workers=min(6,os.cpu_count() or 1)) as pool:
        objects=list(pool.map(compile_one,sources))

    if target=="native":
        run(compiler,*objects,"-lpthread","-lm","-o",BUILD/"host-test")
        return
    web=BUILD/"web"
    web.mkdir(exist_ok=True)
    run("em++","-O2",*objects,"--no-entry","-sMODULARIZE=1","-sEXPORT_NAME=createHekta",
        "-sSINGLE_FILE=1","-sENVIRONMENT=web","-sALLOW_MEMORY_GROWTH=1",
        "-sINITIAL_MEMORY=33554432","-sMAXIMUM_MEMORY=134217728","-sSTACK_SIZE=1048576",
        "-sEXPORTED_FUNCTIONS=['_malloc','_free']","-sEXPORTED_RUNTIME_METHODS=['HEAPU8','HEAPU16','UTF8ToString']",
        "-o",web/"engine.js")
    for f in (ROOT/"web/hekta").iterdir():
        if f.is_file(): shutil.copyfile(f,web/f.name)
    for name in ("LICENSE","NOTICE.md"):
        shutil.copyfile(ROOT/name,web/name)
    print("HEKTA browser target:",web/"index.html")

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target",choices=["fast","native","web"])
    parser.add_argument("--core",type=Path,default=ROOT/"vendor/pocketos")
    args=parser.parse_args()
    build(checkout(args.core.resolve())/"src",args.target)

if __name__=="__main__":
    main()
