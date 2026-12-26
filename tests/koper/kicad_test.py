#!/usr/bin/env python3
"""Lets KiCad itself judge the files that RIZZISTA changed.

    kicad_test.py [--move | --add] FIRST.kicad_sch [...]
    kicad_test.py --draw NUMBER

For each project RIZZISTA changes two of every three parts. KiCad then makes a
netlist of the project before and after. The connections must be the same, and
exactly the changed names and values must differ. With --move every part is
moved, turned and mirrored with its lines instead, and nothing at all may differ.
With --add every sheet gets two new parts with a line between them, and only those
may be new. With --draw RIZZISTA makes NUMBER new drawings at random, and KiCad must find
exactly the connections that RIZZISTA promised. Needs kicad-cli and
build/koper/koper-test; the KiCad version must be able to read the project.
"""
import concurrent.futures
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TOKEN = re.compile(r'\(|\)|"(?:[^"\\]|\\.)*"|[^\s()"]+')


def parse(text):
    stack = [[]]
    for token in TOKEN.findall(text):
        if token == "(":
            stack.append([])
        elif token == ")":
            done = stack.pop()
            stack[-1].append(done)
        else:
            stack[-1].append(re.sub(r"\\(.)", r"\1", token[1:-1]) if token[0] == '"' else token)
    return stack[0][0]


def children(node, name):
    return [n for n in node if isinstance(n, list) and n[0] == name]


def word(node, name):
    found = children(node, name)
    return found[0][1] if found and len(found[0]) > 1 else ""


def netlist(first, target):
    subprocess.run(["kicad-cli", "sch", "export", "netlist", "--format", "kicadsexpr", "-o", target, first],
                   check=True, capture_output=True)
    tree = parse(target.read_text())
    parts = {}
    for part in children(children(tree, "components")[0], "comp"):
        # KiCad 7 rewrites the value of a part with simulation data from KiCad 6.
        simulated = bool(re.search(r"Spice_|Sim\.", str(part)))
        parts[word(part, "ref")] = (word(part, "value"), tuple(sorted(children(part, "tstamps")[0][1:])), simulated)
    nets = {frozenset((word(n, "ref"), word(n, "pin")) for n in children(net, "node"))
            for net in children(children(tree, "nets")[0], "net")}
    return parts, nets


def judge(first, mode):
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        shutil.copytree(first.parent, folder / "new")
        try:
            old_parts, old_nets = netlist(first, folder / "old.net")
        except subprocess.CalledProcessError:
            return "SKIP, this KiCad cannot read it"
        run = subprocess.run([ROOT / "build/koper/koper-test", mode, first.parent, first.name, folder / "new"],
                             check=True, capture_output=True, text=True)
        new_parts, new_nets = netlist(folder / "new" / first.name, folder / "new.net")

    if mode == "--move":
        kinds = [line.split("\t")[0] for line in run.stdout.splitlines()]
        counts = ", ".join(f"{kinds.count(k)} {k}" for k in ("done", "refused", "landed"))
        if (old_parts, old_nets) != (new_parts, new_nets):
            return f"FAIL {len(old_nets ^ new_nets)} connections differ: {[sorted(n)[:5] for n in list(old_nets ^ new_nets)[:4]]}, {counts}"
        return f"PASS {len(old_parts)} parts, {len(old_nets)} nets, {counts}"
    if mode == "--add":
        added = [line.split("\t")[1:3] for line in run.stdout.splitlines() if line.startswith("added")]
        expected = old_nets | {n for r, c in added for n in
                               (frozenset({(r, "1")}), frozenset({(r, "2"), (c, "1")}), frozenset({(c, "2")}))}
        names = {name for pair in added for name in pair}
        old = {name: part for name, part in new_parts.items() if name not in names}
        if not added or len(names) != 2 * len(added) or old != old_parts or set(new_parts) != set(old_parts) | names or new_nets != expected:
            return f"FAIL {len(expected ^ new_nets)} connections differ, {run.stdout[:300]!r}"
        return f"PASS {len(old_parts)} parts, {len(added)} sheets with new parts"
    changes = [line.split("\t") for line in run.stdout.splitlines()]
    refused = [c for c in changes if c[3]]
    names, values, sheets = {}, {}, set()   # Old name to new name, and old name to value.
    current = {name: name for name in old_parts}  # New name to old name.
    for kind, name, text, error in changes:
        if error:
            continue
        if name not in current:
            # Not in the netlist, such as a part that is only on paper.
            continue
        if kind == "name":
            current[text] = current.pop(name)
        else:
            values[current[name]] = text
            sheets.add(old_parts[current[name]][1])
    names = {old: new for new, old in current.items()}

    wrong, unjudged = [], 0
    if set(new_parts) != set(current):
        wrong.append(f"names {sorted(set(new_parts) ^ set(current))[:6]}")
    for old, (value, identity, simulated) in old_parts.items():
        if names[old] not in new_parts:
            continue
        found = new_parts[names[old]][0]
        if simulated:
            unjudged += 1
            continue
        # Other uses of a repeated sheet share the value.
        shared = identity in sheets and found.startswith("New ")
        if found != values.get(old, value) and not shared:
            wrong.append(f"{old} has value {found!r}, expected {values.get(old, value)!r}")
    renamed = {frozenset((names.get(ref, ref), pin) for ref, pin in net) for net in old_nets}
    if renamed != new_nets:
        wrong.append(f"{len(renamed ^ new_nets)} connections differ")
    if wrong:
        return "FAIL " + "; ".join(wrong[:5])
    return f"PASS {len(old_parts)} parts, {len(old_nets)} nets, {len(changes) - len(refused)} changes" + \
        (f", {len(refused)} refused: {refused[0][3]}" if refused else "") + \
        (f", {unjudged} values with simulation data not judged" if unjudged else "")


def judge_drawing(file):
    _, nets = netlist(file, file.with_suffix(".net"))
    expected = {frozenset(tuple(pin.rsplit(".", 1)) for pin in line.split())
                for line in file.with_suffix(".txt").read_text().splitlines()}
    if nets != expected:
        return f"FAIL {len(nets ^ expected)} connections differ: {[sorted(n)[:5] for n in list(nets ^ expected)[:4]]}"
    return f"PASS {len(nets)} nets"


def draw(number):
    with tempfile.TemporaryDirectory() as folder:
        subprocess.run([ROOT / "build/koper/koper-test", "--draw", folder, str(number)], check=True)
        files = sorted(Path(folder).glob("*.kicad_sch"))
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            results = list(pool.map(judge_drawing, files))
    for file, result in zip(files, results):
        print(f"{file.name}: {result}")
    return len(files) != number or any(r.startswith("FAIL") for r in results)


def main():
    if sys.argv[1:2] == ["--draw"]:
        sys.exit(draw(int(sys.argv[2])))
    modes = [a for a in sys.argv[1:] if a in ("--move", "--add")]
    files = [Path(a).resolve() for a in sys.argv[1:] if a not in modes]
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        for file, result in zip(files, pool.map(judge, files, [modes[0] if modes else "--change"] * len(files))):
            failed += result.startswith("FAIL")
            print(f"{file.parent.name}/{file.name}: {result}")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
