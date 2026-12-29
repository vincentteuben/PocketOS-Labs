#!/usr/bin/env python3
"""Stage the already published, silent FENIX engine bytes for browser acceptance.

The package is only a CI input. Do not copy it into ALL IN ONE's artifact;
runtime loads these same stable sibling routes on demand. No game audio/data
from any outside provider is fetched.
"""
from pathlib import Path
import argparse
import concurrent.futures
import json
import subprocess

BASE = "https://vincentteuben.github.io/PocketOS-Labs/"
FILES = {
    "neverball-fenix": ("neverball.js", "neverball.wasm", "neverball.data"),
    "supertuxkart-fenix-race": ("assets.js", "supertuxkart.js", "supertuxkart.wasm", "game.data"),
}
MAX_FILE = 350 * 1024 * 1024


def get(url, dest):
    dest.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(["curl", "--fail", "--silent", "--show-error", "--location",
                    "--retry", "2", "--max-time", "180", "--max-filesize", str(MAX_FILE),
                    url, "-o", str(dest)], check=True)
    if not 0 < dest.stat().st_size <= MAX_FILE:
        raise RuntimeError(f"Missing/oversized engine: {dest}")
    if dest.suffix == ".wasm":
        with dest.open("rb") as f:
            if f.read(4) != b"\0asm": raise RuntimeError(f"Not a WASM binary: {dest}")
    if dest.suffix == ".js":
        with dest.open("rb") as f:
            if f.read(100).lstrip().startswith(b"<!"): raise RuntimeError(f"Not a JS engine: {dest}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=Path("build/web"))
    args = parser.parse_args()
    out = args.output.resolve()
    index = out / "fastlane-releases.json"
    get(BASE + "fastlane-releases.json", index)
    before = json.loads(index.read_text()).get("stable", {})
    tasks = [(route, name) for route, names in FILES.items() for name in names]
    def fetch(item):
        route, name = item
        key = "neverball" if route == "neverball-fenix" else "stk-race"
        release = before.get(key, {}).get("sha", "")
        suffix = "?v=" + release if len(release) == 40 else ""
        get(BASE + route + "/" + name + suffix, out / route / name)
        print("Staged previously published engine:", route, name, flush=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
        list(pool.map(fetch, tasks))
    check = out / "fastlane-releases.verify.json"
    get(BASE + "fastlane-releases.json", check)
    after = json.loads(check.read_text()).get("stable", {})
    check.unlink()
    if any(before.get(key) != after.get(key) for key in ("neverball", "stk-race")):
        raise RuntimeError("Published engines changed during test staging; retry exact release.")
    print("FENIX engine inputs ready; no duplicate game payload in release.")


if __name__ == "__main__":
    main()
