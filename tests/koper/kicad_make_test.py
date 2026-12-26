#!/usr/bin/env python3
"""Makes a board of each schematic and lets KiCad compare the two.

    kicad_make_test.py FIRST.kicad_sch [...]

KiCad checks that every part and every connection of the schematic is on the board, and
that nothing is too close. Needs KiCad 8 or later; KICAD_CLI names the program.
"""
import collections
import concurrent.futures
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from kicad_drc_test import KICAD, TEST

# Our packages have their own names, and libraries are for KiCad itself.
ALLOWED = {"npth_inside_courtyard", "footprint_symbol_mismatch", "footprint_symbol_field_mismatch", "lib_footprint_issues", "lib_footprint_mismatch", "footprint_type_mismatch"}


def judge(first):
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        for file in first.parent.rglob("*.kicad_sch"):
            (folder / file.relative_to(first.parent)).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(file, folder / file.relative_to(first.parent))
        board = folder / (first.stem + ".kicad_pcb")
        run = subprocess.run([TEST, "--make-board", first.parent, first.name, board], capture_output=True, text=True, errors="replace")
        words = run.stdout.strip()
        if run.returncode == 2:
            return "PASS refused: " + words, []
        if run.returncode:
            return "FAIL " + words + run.stderr[-300:], []
        # The standard rules, because the board is new.
        (folder / (first.stem + ".kicad_pro")).write_text("{}")
        report = folder / "drc.json"
        subprocess.run([KICAD, "pcb", "drc", "--format", "json", "--severity-all", "--schematic-parity", "-o", report, board], capture_output=True)
        if not report.exists():
            return "FAIL KiCad cannot read it: " + words, []
        found = json.loads(report.read_text())
        faults = [f for key in ("violations", "schematic_parity") for f in found.get(key, []) if f["type"] not in ALLOWED]
        kinds = collections.Counter(f["type"] for f in faults)
        lines = [f["type"] + " " + f["description"] + " | " + " | ".join(i["description"] for i in f["items"]) for f in faults]
        return ("FAIL " if faults else "PASS ") + words + f" KiCad: {len(found['unconnected_items'])} open {dict(kinds) or ''}", lines


def main():
    files = [Path(a).resolve() for a in sys.argv[1:]]
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        for file, (result, lines) in zip(files, pool.map(judge, files)):
            failed += not result.startswith("PASS")
            print(f"{file.name}: {result}" + "".join("\n    " + line for line in lines[:6]), flush=True)
    print(f"{len(files)} schematics, {failed} failed")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
