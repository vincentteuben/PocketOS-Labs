#!/usr/bin/env python3
"""Compile frozen PocketOS Core directly to freestanding wasm32 with Clang."""
from pathlib import Path
import argparse
import concurrent.futures
import hashlib
import os
import subprocess

ROOT = Path(__file__).resolve().parents[1]
CORE_PIN = "fac3bce1d87224370fe5f2c042545f73f8de8db7"
NEITH_PIN = "96804988a99f1d42095b894b96d19485ffdf7cf1"
EXPORTS = ("__wasm_call_ctors", "rod_init", "rod_input", "rod_exec", "rod_data", "rod_data_size", "rod_text", "rod_text_size", "rod_abi")


def run(*args, **kw):
    subprocess.run(args, check=True, **kw)


def capture(*args, **kw):
    return subprocess.check_output(args, text=True, **kw).strip()


def checkout(path, repo, pin):
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        run("git", "clone", "--no-checkout", f"https://github.com/vincentteuben/{repo}.git", str(path))
        run("git", "-C", str(path), "checkout", "--detach", pin)
        run("git", "-C", str(path), "remote", "set-url", "--push", "origin", f"disabled://{repo}-pinned")
    if capture("git", "-C", str(path), "rev-parse", "HEAD") != pin or capture("git", "-C", str(path), "status", "--porcelain", "--untracked-files=all"):
        raise SystemExit(f"Runtime requires the exact clean pinned {repo} baseline")
    return path.resolve()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--core", type=Path, default=ROOT / "vendor/pocketos")
    parser.add_argument("--neith", type=Path, default=ROOT / "vendor/neith")
    parser.add_argument("--neith-profile", choices=("small", "stress128", "stress1024"), default="small",
                        help="Separate benchmark-only source profile; default runtime remains small")
    args = parser.parse_args()
    core = checkout(args.core.resolve(), "PocketOS", CORE_PIN)
    neith = checkout(args.neith.resolve(), "NEITH", NEITH_PIN)
    out = ROOT / "build/runtime"
    if args.neith_profile != "small":
        out = out / ("experimental128" if args.neith_profile == "stress128" else "experimental1024")
    out.mkdir(parents=True, exist_ok=True)
    binary = out / "PocketOS.wasm"
    compiler = os.environ.get("CLANGXX", "clang++")
    version = capture(compiler, "--version")
    web = core / "src/platform/atum/web"
    runtime = core / "src/platform/atum/interactive"
    flags = ["--target=wasm32", "-std=c++17", "-O2", "-ffreestanding", "-fno-exceptions", "-fno-rtti",
             "-fno-threadsafe-statics", "-fno-use-cxa-atexit", "-nostdlib", "-ffunction-sections", "-fdata-sections",
             "-DPOCKET_OS_FREESTANDING=1", "-I", str(ROOT / "src/runtime"), "-I", str(web), "-I", str(core / "src"), "-I", str(neith / "src")]
    if args.neith_profile != "small":
        flags.append("-DNEITH_SOURCES=" + ("128" if args.neith_profile == "stress128" else "1024"))
    link = ["--target=wasm32", "-nostdlib", "-Wl,--no-entry", "-Wl,-z,stack-size=262144", "-Wl,--export-memory",
            "-Wl,--strip-all", "-Wl,--compress-relocations", "-Wl,--max-memory=2097152", *[f"-Wl,--export={name}" for name in EXPORTS]]
    key = hashlib.sha256((CORE_PIN + NEITH_PIN + version + repr(flags) + repr(link)).encode())
    for path in sorted((ROOT / "src/runtime").glob("*.h")):
        key.update(path.read_bytes())
    base = key.digest()
    key.update(Path(__file__).read_bytes())
    for path in sorted((ROOT / "src/runtime").glob("*.cpp")):
        key.update(path.read_bytes())
    stamp = out / "build.sha256"
    if binary.is_file() and stamp.is_file() and stamp.read_text() == key.hexdigest():
        print(f"Runtime cache hit: {binary}")
        return
    files = [core / f for f in capture("sh", "-c", 'ROOT=.; . ./src/sources.sh; printf "%s" "$POCKETOS_ALL_SOURCES"', cwd=core).split()]
    files += [*sorted((ROOT / "src/runtime").glob("*.cpp")), neith / "src/neith.cpp", web / "runtime.cpp", runtime / "allocator.cpp"]

    def compile_one(item):
        index, filename = item
        obj = out / f"{index:03d}.o"
        obj_stamp = obj.with_suffix(".sha256")
        digest = hashlib.sha256(base + filename.read_bytes()).hexdigest()
        if not obj.is_file() or not obj_stamp.is_file() or obj_stamp.read_text() != digest:
            run(compiler, *flags, "-c", str(filename), "-o", str(obj))
            obj_stamp.write_text(digest)
        return str(obj)

    with concurrent.futures.ThreadPoolExecutor(max_workers=min(6, os.cpu_count() or 1)) as pool:
        compiled = list(pool.map(compile_one, enumerate(files)))
    run(compiler, *link, *compiled, "-o", str(binary))
    stamp.write_text(key.hexdigest())
    print(f"Freestanding Runtime ready: {binary} ({binary.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
