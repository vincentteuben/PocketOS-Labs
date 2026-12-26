#!/usr/bin/env python3
"""Compares the check of a board in RIZZISTA with the design rules check of KiCad.

    kicad_drc_test.py [-v] BOARD.kicad_pcb [...]

Needs KiCad 8 or later; KICAD_CLI names the program. Both use the rules in the project
file beside the board, or those of a new project. Rules that RIZZISTA leaves to KiCad are
named in LEFT_OUT.
"""
import collections
import concurrent.futures
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
KICAD = os.environ.get("KICAD_CLI", "kicad-cli")
TEST = os.environ.get("KOPER_TEST", ROOT / "build/koper/koper-test")

# The rule in KiCad and the number of ours, as in copper.h.
RULES = {
    "shorting_items": "copper", "clearance": "copper", "tracks_crossing": "copper", "hole_clearance": 2, "hole_to_hole": 3,
    "holes_co_located": 3, "copper_edge_clearance": 4, "track_width": 5, "via_diameter": 6, "annular_width": 7, "drill_out_of_range": 8,
    "courtyards_overlap": 9, "invalid_outline": 10, "unconnected_items": 11, "track_dangling": 12, "items_not_allowed": 13, "pth_inside_courtyard": 16, "npth_inside_courtyard": 17,
}
COPPER = (0, 1)


def identities(text):
    """The identity of each item, by the place where it begins."""
    data = text.encode()
    result, stack = {}, []
    for token in re.finditer(rb'"(?:\\.|[^"\\])*"|\(|\)', data):
        kind = token.group()
        if kind == b"(":
            stack.append(token.start())
            known = re.match(rb'\((?:uuid|tstamp) "?([0-9a-fA-F-]+)"?\)', data[token.start():token.start() + 60])
            if known and len(stack) > 1:
                result.setdefault(stack[-2], known[1].decode().lower())
        elif kind == b")":
            stack.pop()
    return result


def judge(board):
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        copy, project = folder / "board.kicad_pcb", board.with_suffix(".kicad_pro")
        shutil.copyfile(board, copy)
        extra = []
        if project.exists():
            shutil.copyfile(project, folder / "board.kicad_pro")
            extra = [folder / "board.kicad_pro"]
        subprocess.run([KICAD, "pcb", "drc", "--format", "json", "--severity-all", "--all-track-errors", "-o", folder / "drc.json", copy], capture_output=True)
        if not (folder / "drc.json").exists():
            return ["SKIP, this KiCad cannot read it"]
        report = json.loads((folder / "drc.json").read_text())
        run = subprocess.run([TEST, "--check-board", board, *extra], capture_output=True, text=True, errors="replace")
    if run.returncode:
        return ["FAIL " + run.stdout + run.stderr]
    known = identities(board.read_text(encoding="utf8", errors="replace"))
    here = set(known.values())

    theirs, ours, words = collections.defaultdict(set), collections.defaultdict(set), {}
    for fault in report["violations"] + report["unconnected_items"]:
        rule = RULES.get(fault["type"])
        if rule is None:
            continue
        pair = frozenset(i["uuid"].lower() for i in fault["items"])
        if fault["type"] == "clearance" and not pair <= here:
            continue  # A teardrop that KiCad made again while reading.
        theirs[rule].add(pair)
        words[rule, pair] = fault["type"] + " " + fault["description"] + " | " + " | ".join(f"{i['description']} {i['pos']['x']:.2f} {i['pos']['y']:.2f}" for i in fault["items"])
    old = set()
    for line in run.stdout.splitlines():
        what, *rest = line.split("\t")
        if what == "result":
            head = "" if rest[3] == "1" else ", not complete"
        if what != "fault":
            continue
        rule, one, other = int(rest[0]), known.get(int(rest[1])), known.get(int(rest[2]))
        if rule == 15:
            old.add(one)
        rule = "copper" if rule in COPPER else rule
        pair = frozenset(i for i in (one, other) if i)
        ours[rule].add(pair)
        words[rule, pair] = words.get((rule, pair), "") + " HERE " + "\t".join(rest)
    result = []
    for rule in dict.fromkeys(RULES.values()):
        a, b = theirs[rule], ours[rule]
        if len(theirs[rule]) >= 199:
            b = b & a  # KiCad stops there.
        if rule in ("copper", 2, 4):
            # An area that must be filled again is told once.
            a = {p for p in a if not p & old}
        if rule == 11:
            # Which two ends of a net are named is free; their number is not.
            if len(a) != len(b):
                result.append(f"open connections: KiCad {len(a)}, here {len(b)}")
                result += ["    " + words[rule, p] for p in sorted(a, key=str)[:4]] + ["    " + words[rule, p] for p in sorted(b, key=str)[:4]]
            continue
        if rule == 10:
            if bool(a) != bool(b):
                result.append(f"edge: KiCad {bool(a)}, here {bool(b)}")
            continue
        if a != b:
            result.append(f"{next(k for k, v in RULES.items() if v == rule)}: {len(a & b)} the same, only KiCad {len(a - b)}, only here {len(b - a)}")
            result += ["    KiCad " + words[rule, p] for p in sorted(a - b, key=str)[:4]] + ["    " + words[rule, p] for p in sorted(b - a, key=str)[:4]]
    counts = ", ".join(f"{len(v)} {next(k for k, n in RULES.items() if n == r)}" for r, v in theirs.items() if v)
    return [("FAIL" if result else "PASS") + head + " " + (counts or "no faults")] + result


def main():
    files = [Path(a).resolve() for a in sys.argv[1:]]
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        for file, result in zip(files, pool.map(judge, files)):
            failed += not result[0].startswith("PASS")
            print(f"{file.name}: " + "\n    ".join(result), flush=True)
    print(f"{len(files)} boards, {failed} failed")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
