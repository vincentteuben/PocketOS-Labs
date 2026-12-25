#!/usr/bin/env python3
"""Build the pinned upstream C engine, without WADs, in the Labs build tree."""
from pathlib import Path
import argparse
import os
import re
import subprocess
from concurrent.futures import ThreadPoolExecutor

ROOT = Path(__file__).resolve().parents[1]
PIN = "e257a09527062bfb986b6e5e0780839b6cbd5b71"
URL = "https://github.com/ozkl/doomgeneric.git"


def run(*args):
    subprocess.run(args, check=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, help="Local, pinned, unmodified upstream checkout")
    args = parser.parse_args()
    source = (args.source or ROOT / "vendor" / "doomgeneric").resolve()
    if args.source is None and not source.exists():
        source.parent.mkdir(parents=True, exist_ok=True)
        run("git", "clone", "--no-checkout", URL, str(source))
        run("git", "-C", str(source), "checkout", "--detach", PIN)

    # Build only the pinned, unmodified upstream revision.
    actual = subprocess.check_output(
        ["git", "-C", str(source), "rev-parse", "HEAD"], text=True
    ).strip()
    if actual != PIN:
        raise SystemExit(f"Wrong engine revision: {actual}; expected {PIN}")
    if subprocess.check_output(["git", "-C", str(source), "status", "--porcelain"], text=True).strip():
        raise SystemExit("Engine checkout must be clean.")

    compile_engine(source)


def compile_engine(source):
    engine = source / "doomgeneric"
    makefile = (engine / "Makefile").read_text()
    objects = re.search(r"^SRC_DOOM\s*=\s*(.+)$", makefile, re.M).group(1).split()
    files = [engine / name.replace(".o", ".c") for name in objects if name != "doomgeneric_xlib.o"]
    build = ROOT / "build" / "engine"
    build.mkdir(parents=True, exist_ok=True)
    cc, cxx = os.environ.get("CC", "cc"), os.environ.get("CXX", "c++")
    defines = ["-DDOOMGENERIC_RESX=320", "-DDOOMGENERIC_RESY=200"]
    cflags = ["-std=gnu99", "-O2", "-w", "-DNORMALUNIX", "-DLINUX", "-D_DEFAULT_SOURCE", *defines]

    def compile_c(src):
        out = build / f"{src.stem}.o"
        run(cc, *cflags, "-I", str(engine), "-c", str(src), "-o", str(out))
        return out

    with ThreadPoolExecutor(max_workers=min(8, os.cpu_count() or 1)) as pool:
        compiled = list(pool.map(compile_c, files))

    run(cxx, "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", *defines,
        "-I", str(engine), str(ROOT / "src/worker/doomgeneric_worker.cpp"),
        str(ROOT / "src/apps/doomlab/bridge.cpp"), *map(str, compiled),
        "-o", str(build / "doomgeneric-worker"), "-lm", "-pthread")
    print(build / "doomgeneric-worker")


if __name__ == "__main__":
    main()
