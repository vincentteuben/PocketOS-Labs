#!/usr/bin/env python3
"""Changes boards at random and lets KiCad judge the result.

    kicad_edit_test.py [--steps N] [--seeds N] BOARD.kicad_pcb [...]

Moves and turns parts, draws tracks and vias and takes them away. KiCad must read the
result, and its design rules check must find the same as ours. Needs KiCad 8 or later, as
kicad_drc_test.py does.
"""
import argparse
import concurrent.futures
import shutil
import subprocess
import tempfile
from pathlib import Path

from kicad_drc_test import TEST, judge


def one(job):
    board, seed, steps = job
    with tempfile.TemporaryDirectory() as folder:
        out = Path(folder) / f"{board.stem}-{seed}.kicad_pcb"
        project = board.with_suffix(".kicad_pro")
        if project.exists():
            shutil.copyfile(project, out.with_suffix(".kicad_pro"))
        run = subprocess.run([TEST, "--edit-board", board, project, str(seed), str(steps), out], capture_output=True, text=True, errors="replace")
        if run.returncode:
            return board, seed, "FAIL", [run.stdout[-1500:] + run.stderr[-500:]]
        return board, seed, run.stdout.splitlines()[0], judge(out) + run.stdout.splitlines()[1:]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--steps", type=int, default=25)
    parser.add_argument("--seeds", type=int, default=2)
    parser.add_argument("boards", nargs="+", type=lambda p: Path(p).resolve())
    args = parser.parse_args()
    jobs = [(b, s, args.steps) for b in args.boards for s in range(1, args.seeds + 1)]
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        for board, seed, done, result in pool.map(one, jobs):
            bad = done == "FAIL" or not result[0].startswith("PASS")
            failed += bad
            print(f"{board.name} {seed}: {done}: " + "\n    ".join(result), flush=True)
    print(f"{len(jobs)} changed boards, {failed} differ from KiCad")
    return failed


if __name__ == "__main__":
    raise SystemExit(1 if main() else 0)
