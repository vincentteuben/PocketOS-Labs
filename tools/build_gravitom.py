#!/usr/bin/env python3
"""GRAVITOM FAST / real PocketOS native host / browser build."""
import argparse
import os
from pathlib import Path
import shutil
from build_koper import checkout, CORE_DIRS
from build_riddim import compile_sources, run

ROOT=Path(__file__).resolve().parents[1]
APP=ROOT/"src/apps/gravitom"
HOST=ROOT/"src/gravitom_host"
BUILD=ROOT/"build/gravitom"

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target",choices=["fast","native","web"])
    target=parser.parse_args().target
    core=checkout(ROOT/"vendor/pocketos")/"src"
    BUILD.mkdir(parents=True,exist_ok=True)
    compiler=os.environ.get("CXX","c++")
    # Keep fixed-step physics reproducible across compiler/CPU FMA defaults.
    # Contracting multiply-add changes contact trajectories and the triple-flip gate.
    flags=["-std=c++17","-O2","-ffp-contract=off","-I",HOST,"-isystem",core]
    if target=="fast":
        run(compiler,*flags,"-Wall","-Wextra","-Werror",ROOT/"tests/gravitom/fast.cpp",APP/"render.cpp",
            core/"graphics/fenix/fenix3d.cpp",core/"graphics/rasta/src/rasta.cpp","-o",BUILD/"fast")
        run(BUILD/"fast")
        return
    sources=sorted(p for d in CORE_DIRS for p in (core/d).rglob("*.cpp"))
    sources += [core/"apps/launcher/launcher.cpp",*sorted(APP.glob("*.cpp")),HOST/"host.cpp"]
    if target=="native":
        objs=compile_sources(compiler,flags,sources+[ROOT/"tests/gravitom/host_test.cpp"],BUILD/"native-objects",core)
        run(compiler,*objs,"-lm","-pthread","-o",BUILD/"host-test")
        run(BUILD/"host-test")
        return
    web=BUILD/"web"
    shutil.rmtree(web,ignore_errors=True)
    shutil.copytree(ROOT/"web/gravitom",web)
    objs=compile_sources("em++",flags,sources+[HOST/"browser.cpp"],BUILD/"web-objects",core)
    run("em++","-O2",*objs,"--no-entry","-sMODULARIZE=1","-sEXPORT_NAME=createGravitom","-sSINGLE_FILE=1",
        "-sENVIRONMENT=web","-sALLOW_MEMORY_GROWTH=1","-sINITIAL_MEMORY=33554432","-sMAXIMUM_MEMORY=134217728",
        "-sSTACK_SIZE=1048576","-sEXPORTED_RUNTIME_METHODS=['HEAPU8','HEAPU16','HEAP16']","-lm","-o",web/"engine.js")
    shutil.copyfile(ROOT/"web/riddim-native/pcm-direct.js",web/"pcm-direct.js")
    shutil.copyfile(ROOT/"web/arcade-controls.js",web/"arcade-controls.js")
    shutil.copyfile(core.parent/"LICENSE",web/"Core-LICENSE.txt")
    shutil.copyfile(ROOT/"LICENSE",web/"LICENSE.txt")
if __name__=="__main__":
    main()
