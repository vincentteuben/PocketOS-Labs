#!/usr/bin/env python3
"""Builds and tests HELLYARD with the pinned, unchanged PocketOS Core and FENIX.

    build_hellyard.py test    all tests, and whether every contract rule has one
    build_hellyard.py design  draws src/apps/hellyard/design.svg, the graphic contract
    build_hellyard.py web     build/hellyard/web, one page without a server
"""
import argparse
import base64
import os
from pathlib import Path
import re
import shutil
import struct

from build_koper import checkout, compile_all, run
from build_yuana import core_sources, run_all

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build/hellyard"
APP = ROOT / "src/apps/hellyard"
HOST = ROOT / "src/hellyard_host"
TESTS = ROOT / "tests/hellyard"
CONTRACT = ROOT / "doc/HELLYARD-CONTRACT.md"
SIZES = [(1280, 720), (1280, 1280), (560, 1200), (320, 270), (240, 320)]
PROGRAM = ".exe" if os.name == "nt" else ""


def coverage(output):
    """Each rule in the contract needs a passed test with its number."""
    rules = set(re.findall(r"^\| ([RWANCPH]\d+) \|", CONTRACT.read_text(encoding="utf-8"), re.M))
    passed = set(re.findall(r"^PASS ([RWANCPH]\d+):", output, re.M))
    missing, unknown = sorted(rules - passed), sorted(passed - rules)
    if "PASS before: the screen size" not in output:
        raise SystemExit("Contract: no test for the screen size")
    if not rules or missing or unknown:
        raise SystemExit(f"Contract: no test for {missing}, unknown rules {unknown}")
    print(f"Contract: {len(rules)} of {len(rules)} rules have a passed test")


def bank(file, name):
    """A file as C++: numbers of eight bytes, which every compiler reads quickly."""
    data = (APP / file).read_bytes()
    data += bytes(-len(data) % 8)
    numbers = struct.unpack(f"<{len(data) // 8}Q", data)
    lines = [",".join(hex(n) + "u" for n in numbers[i:i + 8]) for i in range(0, len(numbers), 8)]
    text = (f"// Made from {file} by tools/build_hellyard.py.\n#include <cstddef>\n#include <cstdint>\nnamespace hellyard {{\n"
            f"extern const uint64_t {name}[];\nextern const size_t {name}_BYTES;\nconst uint64_t {name}[] = {{\n" + ",\n".join(lines) +
            f"}};\nconst size_t {name}_BYTES = {(APP / file).stat().st_size};\n}}\n")
    path = BUILD / (name.lower() + ".cpp")
    if not path.exists() or path.read_text(encoding="utf-8") != text:
        path.write_text(text, encoding="utf-8")
    return path


def banks():
    return [bank("sounds.bin", "SOUND_BANK"), bank("pictures.bin", "PICTURE_BANK")]


def design(compiler, drawing):
    program = BUILD / ("design" + PROGRAM)
    run(compiler, "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", TESTS / "design.cpp", APP / "rules.cpp", APP / "arena.cpp", "-o", program)
    run(program, drawing)


def test(core, compiler, sanitize, only=None):
    # The drawing in the repository has to be the one that the cards and the rules give.
    design(compiler, BUILD / "design.svg")
    if (BUILD / "design.svg").read_text(encoding="utf-8") != (APP / "design.svg").read_text(encoding="utf-8"):
        raise SystemExit("design.svg is out of date: run python3 tools/build_hellyard.py design")
    extra = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"] if sanitize else []
    flags = ["-std=c++17", "-O2", *extra, "-I", HOST, "-isystem", core]
    names = ("rules_test", "drawings_test", "link_test", "view_test", "app_test")
    own = [*sorted(APP.glob("*.cpp")), *banks(), HOST / "host.cpp", *(TESTS / (n + ".cpp") for n in names)]
    objects = compile_all(compiler, flags, core_sources(core) + own, BUILD / ("sanitize" if sanitize else "native"), core)
    shared = [o for o in objects if not o.name.startswith(names)]
    programs = {}
    for name in names:
        programs[name] = BUILD / (name + ("-sanitize" if sanitize else "") + PROGRAM)
        run(compiler, *extra, *(o for o in objects if o.name.startswith(name)), *shared, "-lm", "-pthread", "-o", programs[name])

    jobs = [[program] for program in programs.values()]
    jobs += [[programs["app_test"], w, h] for w, h in SIZES]
    jobs += [[programs["app_test"], start] for start in ("kept", "broken", "prepared", "thumbs", "keys")]
    jobs += [[programs["rules_test"], n] for n in range(5)]
    if only:
        jobs = [job for job in jobs if only in " ".join(map(str, [Path(job[0]).name, *job[1:]]))]
    output, failed = "", False
    for job, code, text in run_all(jobs):
        print(text, end="", flush=True)
        if code:
            print("FAILED:", *job)
            failed = True
        output += text
    if failed:
        raise SystemExit(1)
    if not only:
        coverage(output)


def web(core):
    compiler = shutil.which("em++") or "em++"
    flags = ["-std=c++17", "-O3", "-I", HOST, "-isystem", core]
    sources = core_sources(core) + sorted(APP.glob("*.cpp")) + [*banks(), HOST / "host.cpp", HOST / "browser.cpp"]
    objects = compile_all(compiler, flags, sources, BUILD / "web-objects", core)
    engine = BUILD / "engine.js"
    # The list of objects is too long for one command on some systems.
    listed = BUILD / "web-objects.txt"
    listed.write_text("\n".join(f'"{o.as_posix()}"' for o in objects))
    run(compiler, "-O3", f"@{listed}", "--no-entry", "-sMODULARIZE=1", "-sEXPORT_NAME=createHellyard", "-sSINGLE_FILE=1",
        "-sENVIRONMENT=web", "-sALLOW_MEMORY_GROWTH=1", "-sINITIAL_MEMORY=67108864", "-sMAXIMUM_MEMORY=268435456",
        "-sSTACK_SIZE=1048576", "-sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAPU16,HEAP16", "-lm", "-o", engine)

    # One page that also works from a disk: nothing is fetched.
    source = ROOT / "web/hellyard"
    read = lambda path: path.read_text(encoding="utf-8")
    page = read(source / "index.html")
    picture = 'src="yard.webp"'
    if page.count(picture) != 1:
        raise SystemExit("web/hellyard/index.html misses " + picture)
    page = page.replace(picture, 'src="data:image/webp;base64,' + base64.b64encode((source / "yard.webp").read_bytes()).decode() + '"')
    for place in re.findall(r'<script type="text/plain" data-picture="[a-z0-9.]+"></script>', page):
        file = source / place.split('"')[3]
        page = page.replace(place, place.replace("></", ">" + base64.b64encode(file.read_bytes()).decode() + "</"))
    for tag, name, content in (
            ('<link rel="stylesheet" href="style.css">', "style", read(source / "style.css")),
            ('<script src="engine.js"></script>', "script", read(engine)),
            ('<script src="pcm-direct.js"></script>', "script", read(ROOT / "web/riddim-native/pcm-direct.js")),
            ('<script src="arcade-controls.js"></script>', "script", read(ROOT / "web/arcade-controls.js")),
            ('<script src="link.js"></script>', "script", read(source / "link.js")),
            ('<script src="meet.js"></script>', "script", read(source / "meet.js")),
            ('<script src="app.js"></script>', "script", read(source / "app.js"))):
        if page.count(tag) != 1:
            raise SystemExit("web/hellyard/index.html misses " + tag)
        page = page.replace(tag, f"<{name}>\n" + content.replace("</script", "<\\/script") + f"</{name}>")
    folder = BUILD / "web"
    folder.mkdir(exist_ok=True)
    (folder / "index.html").write_text(page, encoding="utf-8")
    shutil.copyfile(ROOT / "LICENSE", folder / "LICENSE")
    shutil.copyfile(core / "graphics/fenix/LICENSE", folder / "FENIX-LICENSE.txt")
    print("Browser page:", folder / "index.html")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("target", choices=["test", "design", "web"])
    parser.add_argument("--core", type=Path, default=ROOT / "vendor/pocketos")
    parser.add_argument("--only", help="test: only the jobs with this in their name, for example \"app_test\"; then without counting the rules")
    parser.add_argument("--sanitize", action="store_true", help="test: also find memory faults")
    args = parser.parse_args()
    BUILD.mkdir(parents=True, exist_ok=True)
    if args.target == "design":
        design(os.environ.get("CXX", "c++"), APP / "design.svg")
        return
    core = checkout(args.core.resolve()) / "src"
    if args.target == "test":
        test(core, os.environ.get("CXX", "c++"), args.sanitize, args.only)
    else:
        web(core)


if __name__ == "__main__":
    main()
