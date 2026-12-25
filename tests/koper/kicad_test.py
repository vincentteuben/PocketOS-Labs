#!/usr/bin/env python3
"""Lets KiCad itself judge the files that RIZZISTA changed.

    kicad_test.py FIRST.kicad_sch [...]

For each project RIZZISTA changes two of every three parts. KiCad then makes a
netlist of the project before and after. The connections must be the same, and
exactly the changed names and values must differ. Needs kicad-cli and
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


def judge(first):
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        shutil.copytree(first.parent, folder / "new")
        try:
            old_parts, old_nets = netlist(first, folder / "old.net")
        except subprocess.CalledProcessError:
            return "SKIP, this KiCad cannot read it"
        run = subprocess.run([ROOT / "build/koper/koper-test", "--change", first.parent, first.name, folder / "new"],
                             check=True, capture_output=True, text=True)
        new_parts, new_nets = netlist(folder / "new" / first.name, folder / "new.net")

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


def main():
    files = [Path(a).resolve() for a in sys.argv[1:]]
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        for file, result in zip(files, pool.map(judge, files)):
            failed += result.startswith("FAIL")
            print(f"{file.parent.name}/{file.name}: {result}")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
