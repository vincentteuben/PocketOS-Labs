#!/usr/bin/env python3
"""Builds and tests YUANA with the pinned, unchanged PocketOS Core.

    build_yuana.py test      all tests, and whether every contract rule has one
    build_yuana.py routes    records the routes through the levels again (rule L1)
    build_yuana.py web       build/yuana/web, one page without a server
"""
import argparse
import concurrent.futures
import os
from pathlib import Path
import re
import shutil
import subprocess

from build_koper import CORE_DIRS, checkout, compile_all, run

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build/yuana"
APP = ROOT / "src/apps/yuana"
HOST = ROOT / "src/yuana_host"
TESTS = ROOT / "tests/yuana"
CONTRACT = ROOT / "doc/YUANA-CONTRACT.md"
LEVELS = 13
TEST_NAMES = ("rules_test", "route_test", "mango_test", "app_test")
STRICT = ["-Wall", "-Wextra", "-Werror"]
SIZES = [(1280, 720), (800, 480), (480, 270), (640, 480), (480, 800), (320, 240)]


def core_sources(core):
    sources = sorted(p for d in CORE_DIRS for p in (core / d).rglob("*.cpp"))
    return sources + [core / "apps/launcher/launcher.cpp"]


def coverage(output):
    """Each rule in the contract needs a passed test with its number."""
    rules = set(re.findall(r"^\| ([GLA]\d+) \|", CONTRACT.read_text(), re.M))
    passed = set(re.findall(r"^PASS ([GLA]\d+):", output, re.M))
    missing, unknown = sorted(rules - passed), sorted(passed - rules)
    before = {name for name in ("a wrong level", "the screen size") if f"PASS before: {name}" not in output}
    if before:
        raise SystemExit(f"Contract: no test for {before}")
    if not rules or missing or unknown:
        raise SystemExit(f"Contract: no test for {missing}, unknown rules {unknown}")
    print(f"Contract: {len(rules)} of {len(rules)} rules have a passed test")


def small(name, sources, compiler):
    program = BUILD / name
    run(compiler, "-std=c++17", "-O2", *STRICT, "-pedantic", *sources, "-o", program)
    return program


def run_all(jobs, errors=subprocess.STDOUT):
    """As many at the same time as there are processors. Gives (job, exit code, words), in order."""
    def one(job):
        done = subprocess.run([str(part) for part in job], cwd=ROOT, stdout=subprocess.PIPE, stderr=errors, text=True)
        return job, done.returncode, done.stdout
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        yield from pool.map(one, jobs)


def routes(compiler):
    """One search for each level; each takes about half a minute."""
    program = small("route-finder", [TESTS / "route_finder.cpp", APP / "game.cpp", APP / "levels.cpp"], compiler)
    found = []
    for job, code, words in run_all([[program, n] for n in range(LEVELS)], None):
        if code:
            raise SystemExit(f"Level {job[1]} has no route: {words}")
        found.append(words)
    (TESTS / "routes.h").write_text(
        "#pragma once\n\n// Recorded by tools/build_yuana.py routes. One letter holds the buttons for six steps:\n"
        "// 'a' plus 1 for left, 2 for right and 4 for jump.\n"
        "constexpr const char* ROUTES[] = {\n" + "".join(found) + "};\n")
    print("Routes:", TESTS / "routes.h")


def test(core, compiler, sanitize):
    extra = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"] if sanitize else []
    flags = ["-std=c++17", "-O2", *extra, "-I", HOST, "-isystem", core]
    own = [*sorted(APP.glob("*.cpp")), HOST / "host.cpp", *(TESTS / n for n in (n + ".cpp" for n in TEST_NAMES))]
    objects = compile_all(compiler, flags, core_sources(core) + own, BUILD / ("sanitize" if sanitize else "native"), core)
    tests = {n: [o for o in objects if o.name.startswith(n)] for n in TEST_NAMES}
    shared = [o for o in objects if not any(o in t for t in tests.values())]

    output = ""
    for name, objects_of_test in tests.items():
        program = BUILD / (name + ("-sanitize" if sanitize else ""))
        run(compiler, *extra, *objects_of_test, *shared, "-lm", "-pthread", "-o", program)
    jobs = [[BUILD / (n + ("-sanitize" if sanitize else ""))] for n in tests if n != "mango_test"]
    jobs += [[BUILD / ("mango_test" + ("-sanitize" if sanitize else "")), n] for n in range(LEVELS)]
    jobs += [[BUILD / ("app_test" + ("-sanitize" if sanitize else "")), str(w), str(h)] for w, h in SIZES]
    jobs += [[BUILD / ("app_test" + ("-sanitize" if sanitize else "")), start] for start in ("kept", "long", "old")]
    failed = False
    for job, code, text in run_all(jobs):
        print(text, end="", flush=True)
        if code:
            print("FAILED:", *job)
            failed = True
        output += text
    if failed:
        raise SystemExit(1)
    coverage(output)


def web(core):
    flags = ["-std=c++17", "-O2", "-I", HOST, "-isystem", core]
    sources = core_sources(core) + sorted(APP.glob("*.cpp")) + [HOST / "host.cpp", HOST / "browser.cpp"]
    objects = compile_all("em++", flags, sources, BUILD / "web-objects", core)
    engine = BUILD / "engine.js"
    run("em++", "-O2", *objects, "--no-entry", "-sMODULARIZE=1", "-sEXPORT_NAME=createYuana", "-sSINGLE_FILE=1",
        "-sENVIRONMENT=web", "-sALLOW_MEMORY_GROWTH=1", "-sINITIAL_MEMORY=67108864", "-sMAXIMUM_MEMORY=268435456",
        "-sSTACK_SIZE=1048576", "-sEXPORTED_RUNTIME_METHODS=['HEAPU8','HEAPU16','HEAP16']", "-lm", "-o", engine)

    # One page that also works from a disk: nothing is fetched, nothing is sent.
    source = ROOT / "web/yuana"
    page = (source / "index.html").read_text()
    for tag, name, content in (
            ('<link rel="stylesheet" href="style.css">', "style", (source / "style.css").read_text()),
            ('<script src="engine.js"></script>', "script", engine.read_text()),
            ('<script src="pcm-direct.js"></script>', "script", (ROOT / "web/riddim-native/pcm-direct.js").read_text()),
            ('<script src="arcade-controls.js"></script>', "script", (ROOT / "web/arcade-controls.js").read_text()),
            ('<script src="app.js"></script>', "script", (source / "app.js").read_text())):
        if page.count(tag) != 1:
            raise SystemExit("web/yuana/index.html misses " + tag)
        page = page.replace(tag, f"<{name}>\n" + content.replace("</script", "<\\/script") + f"</{name}>")
    folder = BUILD / "web"
    folder.mkdir(exist_ok=True)
    (folder / "index.html").write_text(page)
    # The page remains self-contained; FAST LANE also inventories the exact built engine.
    shutil.copyfile(engine, folder / "engine.js")
    shutil.copyfile(ROOT / "LICENSE", folder / "LICENSE")
    shutil.copyfile(core.parent / "LICENSE", folder / "Core-LICENSE.txt")
    print("Browser page:", folder / "index.html")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("target", choices=["test", "routes", "web"])
    parser.add_argument("--core", type=Path, default=ROOT / "vendor/pocketos")
    parser.add_argument("--sanitize", action="store_true", help="test: also find memory faults")
    args = parser.parse_args()
    BUILD.mkdir(parents=True, exist_ok=True)
    compiler = os.environ.get("CXX", "c++")

    if args.target == "routes":
        routes(compiler)
        return
    core = checkout(args.core.resolve()) / "src"
    if args.target == "test":
        test(core, compiler, args.sanitize)
    else:
        web(core)


if __name__ == "__main__":
    main()
