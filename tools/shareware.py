#!/usr/bin/env python3
"""Stage and verify the sole permitted, maintainer-supplied shareware IWAD."""
from pathlib import Path
import argparse
import hashlib
import json
import shutil
import zipfile

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "assets/doom-shareware"
MANIFEST = {
    "path": "demo/DOOM1.WAD",
    "bytes": 4196020,
    "sha256": "bb449c7480e9a02a62012d041406e8e43daa51caa0650646d1307d8650b8f837",
    "version": "1.8"
}


def verify_wad(path):
    if not path.is_file() or path.stat().st_size != MANIFEST["bytes"]:
        raise SystemExit(f"Wrong or missing shareware IWAD: {path}")
    if hashlib.sha256(path.read_bytes()).hexdigest() != MANIFEST["sha256"]:
        raise SystemExit(f"Shareware IWAD integrity check failed: {path}")


def stage_shareware(output):
    source = ASSETS / "DOOM1.WAD"
    verify_wad(source)
    target = output / MANIFEST["path"]
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, target)
    shutil.copyfile(ASSETS / "NOTICE.md", target.parent / "NOTICE.md")
    (output / "default-iwad.json").write_text(json.dumps(MANIFEST, indent=2) + "\n")


def verify_distribution(output):
    data = sorted(str(p.relative_to(output)) for p in output.rglob("*")
                  if p.is_file() and p.suffix.lower() in {".wad", ".dat"})
    if data != [MANIFEST["path"]]:
        raise SystemExit(f"Unexpected game data in browser build: {data}")
    verify_wad(output / MANIFEST["path"])
    if json.loads((output / "default-iwad.json").read_text()) != MANIFEST:
        raise SystemExit("Incorrect default IWAD manifest")
    if (output / "demo/NOTICE.md").read_bytes() != (ASSETS / "NOTICE.md").read_bytes():
        raise SystemExit("Missing or altered shareware notice")
    with zipfile.ZipFile(output / "source.zip") as archive:
        if any(Path(n).suffix.lower() in {".wad", ".dat"} for n in archive.namelist()):
            raise SystemExit("Game data leaked into GPL source archive")
    print("Shareware distribution: exact pinned IWAD only; source archive WAD-free PASS")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--distribution", type=Path)
    args = parser.parse_args()
    verify_wad(ASSETS / "DOOM1.WAD")
    if args.distribution:
        verify_distribution(args.distribution)
    else:
        print("Shareware source SHA-256 and length PASS")
