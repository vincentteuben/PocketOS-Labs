#!/usr/bin/env python3
"""Build a PocketOS-only Labs target and the pinned, GPL Doomgeneric engine."""
from pathlib import Path
import argparse
import concurrent.futures
import os
import re
import shutil
import subprocess
import zipfile
from shareware import stage_shareware

ROOT = Path(__file__).resolve().parents[1]
ENGINE_PIN = "e257a09527062bfb986b6e5e0780839b6cbd5b71"
CORE_PIN = "fac3bce1d87224370fe5f2c042545f73f8de8db7"


def run(*argv):
    subprocess.run(argv, check=True)


def checkout(path, url, pin):
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        run("git", "clone", "--no-checkout", url, str(path))
        run("git", "-C", str(path), "checkout", "--detach", pin)
    actual = subprocess.check_output(["git", "-C", str(path), "rev-parse", "HEAD"], text=True).strip()
    if actual != pin or subprocess.check_output(["git", "-C", str(path), "status", "--porcelain"], text=True).strip():
        raise SystemExit(f"Expected clean pinned checkout: {path} at {pin}")
    return path


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--engine", type=Path)
    parser.add_argument("--core", type=Path)
    parser.add_argument("--output", type=Path, default=ROOT / "build/web")
    args = parser.parse_args()
    engine = checkout(args.engine or ROOT / "vendor/doomgeneric", "https://github.com/ozkl/doomgeneric.git", ENGINE_PIN)
    core = checkout(args.core or ROOT / "vendor/pocketos", "https://github.com/vincentteuben/PocketOS.git", CORE_PIN)
    src = engine / "doomgeneric"
    core_src = core / "src"
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    objdir = ROOT / "build/web-objects"
    objdir.mkdir(parents=True, exist_ok=True)
    defines = ["-DDOOMGENERIC_RESX=320", "-DDOOMGENERIC_RESY=200"]
    cflags = ["-std=gnu99", "-O2", "-w", "-DNORMALUNIX", "-DLINUX", "-D_DEFAULT_SOURCE", "-fno-common", *defines]
    cxxflags = ["-std=c++17", "-O2", *defines, "-I", str(ROOT / "src/web"), "-I", str(core_src), "-I", str(src)]
    objects = re.search(r"^SRC_DOOM\s*=\s*(.+)$", (src / "Makefile").read_text(), re.M).group(1).split()
    cfiles = [src / name.replace(".o", ".c") for name in objects if name not in ("doomgeneric_xlib.o", "i_sound.o")]
    cfiles.append(ROOT / "src/web/web_sound.c")
    # Same set as the previously captured headless Core target. No production app
    # list, PocketOS platform backend, or generated game data is included.
    dirs = ["core", "drivers", "services", "resources", "graphics", "runtime", "vm", "silk"]
    cppfiles = sorted(p for directory in dirs for p in (core_src / directory).rglob("*.cpp"))
    # Compile the original launcher and small, compatible native catalogue.
    cppfiles.extend(core_src / "apps" / name / (name + ".cpp")
                    for name in ("launcher", "hello_world", "fountain", "theme"))
    cppfiles.append(ROOT / "src/web/browser.cpp")

    def compile_source(item):
        i, path = item
        target = objdir / f"{i:03d}-{path.stem}.o"
        if path.suffix == ".c":
            run("emcc", *cflags, "-I", str(src), "-c", str(path), "-o", str(target))
        else:
            run("em++", *cxxflags, "-c", str(path), "-o", str(target))
        return str(target)

    with concurrent.futures.ThreadPoolExecutor(max_workers=min(6, os.cpu_count() or 1)) as pool:
        compiled = list(pool.map(compile_source, enumerate(cfiles + cppfiles)))
    run("em++", "-O2", *compiled, "-lm", "--no-entry",
        "-sMODULARIZE=1", "-sEXPORT_NAME=createDoomLab", "-sSINGLE_FILE=1",
        "-sALLOW_MEMORY_GROWTH=1", "-sINITIAL_MEMORY=67108864", "-sMAXIMUM_MEMORY=268435456",
        "-sASYNCIFY=1", "-sASYNCIFY_STACK_SIZE=65536", "-sFORCE_FILESYSTEM=1",
        "-sEXPORTED_RUNTIME_METHODS=['FS','ccall']", "-o", str(output / "engine.js"))

    for name in ("index.html", "style.css", "audio.js", "iwad.js", "app.js", "manifest.webmanifest"):
        shutil.copyfile(ROOT / "web" / name, output / name)

    shutil.copytree(ROOT / "web/riddim", output / "riddim-prototype", dirs_exist_ok=True)
    shutil.copytree(ROOT / "web/riddim-entry", output / "riddim", dirs_exist_ok=True)
    stage_shareware(output)

    # Distribute the complete corresponding engine and Core source alongside
    # the linked GPL browser build, without any user game data.
    with zipfile.ZipFile(output / "source.zip", "w", zipfile.ZIP_DEFLATED) as archive:
        for directory, prefix in ((src, "doomgeneric/doomgeneric"), (core_src, "PocketOS/src"),
                                  (ROOT / "src/web", "PocketOS-Labs/src/web"), (ROOT / "web", "PocketOS-Labs/web")):
            for path in directory.rglob("*"):
                if path.is_file() and path.suffix.lower() not in {".wad", ".o", ".wasm", ".dat", ".exe"}:
                    archive.write(path, f"{prefix}/{path.relative_to(directory)}")
        for path, dest in [(engine / "LICENSE", "doomgeneric/LICENSE"),
                           (core / "LICENSE", "PocketOS/LICENSE"),
                           (ROOT / "licenses/GPL-2.0.txt", "PocketOS-Labs/licenses/GPL-2.0.txt"),
                           (ROOT / "tools/build_web.py", "PocketOS-Labs/tools/build_web.py"),
                           (ROOT / "tools/shareware.py", "PocketOS-Labs/tools/shareware.py"),
                           (ROOT / "assets/doom-shareware/NOTICE.md", "PocketOS-Labs/assets/doom-shareware/NOTICE.md"),
                           (ROOT / "NOTICE.md", "PocketOS-Labs/NOTICE.md"),
                           (ROOT / "README.md", "PocketOS-Labs/README.md")]:
            if path.is_file():
                archive.write(path, dest)
        for name in ("boot_identity.h", "euid.h"):
            archive.write(ROOT / "src/runtime" / name, "PocketOS-Labs/src/runtime/" + name)
    print("Web target:", output)


if __name__ == "__main__":
    main()

