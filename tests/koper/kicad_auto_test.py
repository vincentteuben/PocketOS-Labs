#!/usr/bin/env python3
"""Draws all connections of boards at once and lets KiCad judge the result.

    kicad_auto_test.py [--seconds N] [--variants N] FILE [...]

Of a .kicad_pcb the tracks go first; of a .kicad_sch a new board is made. KiCad may find
nothing that it did not find before the tracks were there, and what RIZZISTA says is
connected has to be connected. With --variants it goes on to another drawing, which
comes in the place of the first one. Needs KiCad 8 or later; KICAD_CLI names the program.
"""
import argparse
import collections
import concurrent.futures
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from kicad_drc_test import KICAD, TEST

KINDS = {"clearance", "shorting_items", "tracks_crossing", "hole_clearance", "hole_to_hole", "holes_co_located", "copper_edge_clearance",
         "track_dangling", "via_dangling", "track_width", "items_not_allowed", "annular_width", "via_diameter"}


def faults(board):
    report = board.with_suffix(".json")
    subprocess.run([KICAD, "pcb", "drc", "--format", "json", "--severity-all", "-o", report, board], capture_output=True)
    found = json.loads(report.read_text())
    return collections.Counter(v["type"] for v in found["violations"] if v["type"] in KINDS), len(found["unconnected_items"])


def judge(file, seconds, variants):
    with tempfile.TemporaryDirectory() as folder:
        start, before, after = (Path(folder) / f"{name}.kicad_pcb" for name in ("start", "before", "after"))
        rules = file.with_suffix(".kicad_pro")
        if file.suffix == ".kicad_sch":
            made = subprocess.run([TEST, "--make-board", file.parent, file.name, start], capture_output=True, text=True, errors="replace")
            if made.returncode:
                return "PASS refused: " + made.stdout.strip()
            rules = Path(folder) / "none"
            rules.write_text("{}")
        else:
            shutil.copyfile(file, start)
        for board in (before, after):
            if rules.exists():
                shutil.copyfile(rules, board.with_suffix(".kicad_pro"))
        subprocess.run([TEST, "--auto-board", start, rules, "0", before], capture_output=True)
        run = subprocess.run([TEST, "--auto-board", start, rules, str(seconds), after, str(variants)], capture_output=True, text=True, errors="replace")
        words = run.stdout.strip()
        if run.returncode:
            return "FAIL " + words + run.stderr[-300:]
        (old, open_before), (new, still) = faults(before), faults(after)
        worse = {kind: f"{old[kind]} -> {number}" for kind, number in new.items() if number > old[kind]}
        made, total = (int(word) for word in words.replace("of ", "").split()[:2])
        wrong = still > max(total, open_before) - made
        return ("FAIL " if worse or wrong else "PASS ") + words + f" KiCad: {still} open {worse or ''}"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--seconds", type=float, default=15)
    parser.add_argument("--variants", type=int, default=0)
    parser.add_argument("files", nargs="+", type=lambda a: Path(a).resolve())
    args = parser.parse_args()
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        for file, result in zip(args.files, pool.map(lambda f: judge(f, args.seconds, args.variants), args.files)):
            failed += not result.startswith("PASS")
            print(f"{file.name}: {result}", flush=True)
    print(f"{len(args.files)} files, {failed} failed")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
