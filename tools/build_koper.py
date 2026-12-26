#!/usr/bin/env python3
"""Builds RIZZISTA with the pinned, unchanged PocketOS Core.

    build_koper.py linux     build/koper/koper, a window (needs SDL2)
    build_koper.py test      build/koper/koper-test, without a window
    build_koper.py web       build/koper/web, one page without a server
    build_koper.py tab5      runs it on the processor of a Tab5 in QEMU, and counts
                             (needs riscv32-esp-elf-g++, or RV32_CXX, and qemu-system-riscv32)
"""
import argparse
import concurrent.futures
import hashlib
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
CORE_PIN = "fac3bce1d87224370fe5f2c042545f73f8de8db7"
CORE_URL = "https://github.com/vincentteuben/PocketOS.git"
CORE_DIRS = ["core", "drivers", "services", "resources", "graphics", "runtime", "vm", "silk"]


def run(*argv):
    subprocess.run([str(a) for a in argv], check=True)


def checkout(path):
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        run("git", "clone", "--no-checkout", CORE_URL, path)
        run("git", "-C", path, "checkout", "--detach", CORE_PIN)

    def git(*args):
        return subprocess.check_output(["git", "-C", str(path), *args], text=True).strip()

    if git("rev-parse", "HEAD") != CORE_PIN or git("status", "--porcelain"):
        raise SystemExit(f"Expected a clean PocketOS checkout at {CORE_PIN}: {path}")
    return path


def example_header(target):
    content = "#pragma once\n\n// Generated from examples/koper.\n"
    for name, file in (("SHEET", "blinking-lights.kicad_sch"), ("BOARD", "blinking-lights.kicad_pcb"), ("STUDIO_SHEET", "555-blinker.kicad_sch"), ("STUDIO_BOARD", "555-blinker.kicad_pcb")):
        text = (ROOT / "examples/koper" / file).read_text()
        # A compiler limits one literal, so the text is cut in parts.
        parts = [text[i:i + 8000] for i in range(0, len(text), 8000)]
        body = "\n".join(f'R"KOPER({p})KOPER"' for p in parts)
        content += f"constexpr char KOPER_EXAMPLE_{name}[] =\n{body};\n"
    if not target.exists() or target.read_text() != content:
        target.write_text(content)


def compile_all(compiler, flags, sources, folder, core):
    folder.mkdir(parents=True, exist_ok=True)

    def compile_one(path):
        key = hashlib.sha1(str(path).encode()).hexdigest()[:8]
        target = folder / f"{path.stem}-{key}.o"
        # Core never changes at this pin; our own files always compile again.
        if core not in path.parents or not target.exists():
            own = ["-w"] if core in path.parents else ["-Wall", "-Wextra", "-Werror"]
            run(compiler, *flags, *own, "-c", path, "-o", target)
        return target

    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 1) as pool:
        return list(pool.map(compile_one, sources))


def run_tab5(core, build, sources, flags):
    # The settings of the Tab5 firmware, but for the extensions that QEMU does not know.
    machine = ["-march=rv32imafc_zicsr_zifencei", "-mabi=ilp32f"]
    flags = [*machine, "-ffunction-sections", "-fdata-sections", "-fno-exceptions", "-fno-rtti", "-D_GNU_SOURCE",
             "-DKOPER_MAX_MEGABYTES=1", *["-std=gnu++2b" if f == "-std=c++17" else f for f in flags], "-I", ROOT / "src"]
    compiler = os.environ.get("RV32_CXX", "riscv32-esp-elf-g++")
    rv32 = core / "platform/rv32_budget"
    objects = compile_all(compiler, flags, sources + [rv32 / "machine.cpp", ROOT / "tests/koper/tab5/budget.cpp"],
                          build / "tab5", core)
    program = build / "tab5.elf"
    run(compiler, *machine, "-nostartfiles", "-T", rv32 / "machine.ld", "-Wl,--gc-sections,--no-warn-rwx-segments,--no-warnings",
        "-Wl,--wrap=malloc,--wrap=free", *objects, "-lstdc++", "-lm", "-o", program)
    run("qemu-system-riscv32", "-M", "virt", "-m", "256", "-icount", "shift=0", "-display", "none", "-serial", "none",
        "-monitor", "none", "-bios", "none", "-chardev", "stdio,id=out", "-semihosting-config",
        "enable=on,target=native,chardev=out", "-kernel", program)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("target", choices=["linux", "test", "web", "tab5"])
    parser.add_argument("--core", type=Path, default=ROOT / "vendor/pocketos")
    parser.add_argument("--sanitize", action="store_true", help="linux and test: find memory faults")
    args = parser.parse_args()

    core = checkout(args.core.resolve()) / "src"
    build = ROOT / "build/koper"
    build.mkdir(parents=True, exist_ok=True)
    example_header(build / "example.h")

    sources = sorted(p for d in CORE_DIRS for p in (core / d).rglob("*.cpp"))
    sources += sorted((ROOT / "src/apps/koper").glob("*.cpp"))
    sources += [ROOT / "src/koper_host/host.cpp"]
    flags = ["-std=c++17", "-O2", "-I", ROOT / "src/koper_host", "-I", build, "-isystem", core]

    if args.target == "tab5":
        run_tab5(core, build, sources, flags)
        return

    if args.target != "web":
        window = args.target == "linux"
        sdl = [subprocess.check_output(["sdl2-config", o], text=True).split() if window else []
               for o in ("--cflags", "--libs")]
        own = [ROOT / "src/koper_host/linux.cpp"] if window else sorted((ROOT / "tests/koper").glob("*.cpp"))
        extra = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"] if args.sanitize else []
        folder = build / ("sanitize" if args.sanitize else "linux")
        objects = compile_all(os.environ.get("CXX", "clang++"), flags + extra + sdl[0],
                              sources + own, folder, core)
        output = build / (("koper" if window else "koper-test") + ("-sanitize" if args.sanitize else ""))
        run(os.environ.get("CXX", "clang++"), *extra, *objects, *sdl[1], "-lpthread", "-lm", "-o", output)
        print("Program:", output)
        return

    objects = compile_all("em++", flags, sources + [ROOT / "src/koper_host/browser.cpp"], build / "web-objects", core)
    web = build / "web"
    web.mkdir(exist_ok=True)
    engine = build / "engine.js"
    run("em++", "-O2", *objects, "--no-entry", "-sMODULARIZE=1", "-sEXPORT_NAME=createKoper", "-sSINGLE_FILE=1",
        "-sENVIRONMENT=web", "-sALLOW_MEMORY_GROWTH=1", "-sINITIAL_MEMORY=33554432", "-sMAXIMUM_MEMORY=536870912",
        "-sSTACK_SIZE=1048576", "-sEXPORTED_FUNCTIONS=['_malloc','_free']",
        "-sEXPORTED_RUNTIME_METHODS=['HEAPU8','HEAPU16','stringToUTF8','lengthBytesUTF8','UTF8ToString']", "-o", engine)

    # One page that also works from a disk: nothing is fetched, nothing is sent.
    page = (ROOT / "web/koper/index.html").read_text()
    style = (ROOT / "web/koper/style.css").read_text()
    script = (ROOT / "web/koper/app.js").read_text()
    page = page.replace('<link rel="stylesheet" href="style.css">', f"<style>\n{style}</style>")
    page = page.replace('<script src="engine.js"></script>',
                        "<script>" + engine.read_text().replace("</script", "<\\/script") + "</script>")
    page = page.replace('<script src="app.js"></script>', f"<script>\n{script}</script>")
    (web / "index.html").write_text(page)
    (web / "studio.html").write_text(page.replace("<body>", '<body data-studio="1">'))
    for name in ("LICENSE", "NOTICE.md"):
        shutil.copyfile(ROOT / name, web / name)
    print("Browser page:", web / "index.html")


if __name__ == "__main__":
    main()
