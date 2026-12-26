#!/usr/bin/env python3
"""Compares the electrical check of RIZZISTA with that of KiCad.

    kicad_erc_test.py FIRST.kicad_sch [...]     projects, with the standard settings of KiCad
    kicad_erc_test.py --random NUMBER [SEED]    projects made at random

Needs KiCad 8 or later, which has "kicad-cli sch erc"; KICAD_CLI names the program.
Both the connections and the faults must be the same. A fault is compared by its
place, or by its net where the two may point at another pin of the same net. KiCad
lists a fault of a name or a cross below the main sheet, whatever sheet it is on, so
there the file does not count.
"""
import collections
import concurrent.futures
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import kicad_test
from random_project import make

ROOT = Path(__file__).resolve().parents[2]
KICAD = os.environ.get("KICAD_CLI", "kicad-cli")

# How each rule of KiCad is called here, and how it is compared.
RULES = {
    "pin_not_connected": ("This pin is not connected", "place"),
    "pin_not_driven": ("An input without a signal", "net"),
    "power_pin_not_driven": ("Nothing feeds this supply", "net"),
    "pin_to_pin": ("These pins should not meet", "net"),
    "no_connect_connected": ("Marked as not connected, but it is", "point"),
    "no_connect_dangling": ("This cross is on nothing", "number"),
    "label_dangling": ("This name is on nothing", "point"),
    "isolated_pin_label": ("A name with one pin only", "point"),
    "wire_dangling": ("This line connects nothing", "number"),
    "unconnected_wire_endpoint": ("This line ends on nothing", "number"),
    "multiple_net_names": ("Two names on one connection", "net"),
    "same_local_global_label": ("One name, used in two ways", "some"),
    "similar_labels": ("Names that differ in capitals only", "some"),
    "hier_label_mismatch": ("Sheet and label do not match", "place"),
    "missing_unit": ("Not all of this chip is placed", "number"),
    "missing_power_pin": ("Not all of this chip is placed", "errors"),
    "different_unit_net": ("One pin on two connections", "some"),
    "duplicate_pins": ("One pin on two connections", "some"),
    "different_unit_footprint": ("One chip with two footprints", "number"),
    "duplicate_sheet_names": ("Two sheets have this name", "some"),
    "bus_to_net_conflict": ("A bus and a line are mixed up", "some"),
    "net_not_bus_member": ("This line is not in the bus", "number"),
    "ground_pin_not_ground": ("A ground pin that is not on ground", "place"),
    "unit_value_mismatch": ("One chip with two values", "number"),
}

# What RIZZISTA leaves to KiCad, as doc/RIZZISTA.md says.
LEFT_OUT = {
    "footprint_link_issues", "footprint_filter", "lib_symbol_issues", "lib_symbol_mismatch", "endpoint_off_grid", "simulation_model_issue",
    "undefined_netclass", "conflicting_netclasses", "unresolved_variable", "field_name_whitespace", "stacked_pin_name", "four_way_junction", "single_global_label",
}

# The same thing below another heading.
PART_OF = {
    "missing_input_pin": "Not all of this chip is placed", "missing_bidi_pin": "Not all of this chip is placed",
    "same_local_global_power": "One name, used in two ways", "similar_power": "Names that differ in capitals only",
    "similar_label_and_power": "Names that differ in capitals only", "label_multiple_wires": "Not every KiCad reads this the same",
    "duplicate_reference": "Two parts have this name", "unannotated": "This part has no number yet",
}


def key(file, x, y):
    return file, round(x, 2), round(y, 2)


def sheets_of(folder, first):
    """The file of each sheet, by its path of identities."""
    result = {}

    def visit(file, path):
        tree = kicad_test.parse((folder / file).read_text(encoding="utf8"))
        path = path or "/" + kicad_test.word(tree, "uuid")
        result[path] = file
        for sheet in kicad_test.children(tree, "sheet"):
            names = [p[2] for p in kicad_test.children(sheet, "property") if p[1] in ("Sheetfile", "Sheet file")]
            if names and (folder / names[0]).exists():
                visit(names[0], path + "/" + kicad_test.word(sheet, "uuid"))

    visit(first, "")
    return result


def marks(folder, files):
    """The places of all names and power signs, of all crosses and of all power flags."""
    names, crosses, flags = set(), set(), set()
    for file in files:
        sheet = kicad_test.parse((folder / file).read_text(encoding="utf8"))
        for kind in ("label", "global_label", "hierarchical_label", "no_connect", "symbol"):
            for item in kicad_test.children(sheet, kind):
                goal = crosses if kind == "no_connect" else names
                if kind == "symbol":
                    reference = next((p[2] for p in kicad_test.children(item, "property") if p[1] == "Reference"), "")
                    if not reference.startswith("#"):
                        continue
                    goal = flags if reference.startswith("#FLG") else names
                at = kicad_test.children(item, "at")[0]
                goal.add(key(Path(file).name, float(at[1]), float(at[2])))
    return names, crosses, flags


def judge(first):
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder) / "p"
        shutil.copytree(first.parent, folder, ignore=lambda _, names: [n for n in names if n.endswith((".kicad_pcb", ".kicad_pro", ".step", ".stp", ".wrl"))])
        target = folder / "erc.json"
        subprocess.run([KICAD, "sch", "erc", "--format", "json", "--severity-all", "-o", target, folder / first.name], capture_output=True)
        subprocess.run([KICAD, "sch", "export", "netlist", "--format", "kicadsexpr", "-o", folder / "list.net", folder / first.name], capture_output=True)
        if not target.exists() or not (folder / "list.net").exists():
            return "SKIP, this KiCad cannot read it"
        report = json.loads(target.read_text())
        tree = kicad_test.parse((folder / "list.net").read_text())
        files = sheets_of(folder, first.name)
        marked = marks(folder, set(files.values()))
        run = subprocess.run([ROOT / "build/koper/koper-test", "--check", folder, first.name], check=True, capture_output=True, text=True, errors="replace")

    nets, net_of, ours = [], {}, collections.defaultdict(list)
    for line in run.stdout.splitlines():
        what, *rest = line.split("\t")
        if what == "problem":
            return "SKIP, " + rest[0]
        if what == "net":
            nets.append(frozenset(zip(rest[::2], rest[1::2])))
        elif what == "place":
            net_of[key(rest[0], float(rest[1]), float(rest[2]))] = len(nets)
        elif what != "name":
            ours[rest[1]].append((key(rest[3], float(rest[5]), float(rest[6])), rest[2], rest[7]))

    wrong = []
    theirs = {frozenset((kicad_test.word(n, "ref"), kicad_test.word(n, "pin")) for n in kicad_test.children(net, "node"))
              for net in kicad_test.children(kicad_test.children(tree, "nets")[0], "net")}
    known = {end for net in theirs for end in net}  # KiCad leaves out parts that are only on paper.
    mine = {frozenset(net & known) for net in nets} - {frozenset()}
    # Where names meet by way of a sheet only the user can tell what is meant.
    unclear = {nets[net_of[f[0]] - 1] for f in ours.get("Not every KiCad reads this the same", []) if "KiCad may" in f[2]}
    if unclear:
        return f"SKIP, {len(unclear)} nets that KiCad may read in another way"
    if mine != theirs:
        wrong.append(f"{len(mine ^ theirs)} connections differ, KiCad {[sorted(n)[:6] for n in list(theirs - mine)[:3]]}, here {[sorted(n)[:6] for n in list(mine - theirs)[:3]]}")

    found = collections.defaultdict(list)
    for sheet in report["sheets"]:
        file = Path(files.get(sheet["uuid_path"], sheet["path"])).name
        for fault in sheet["violations"]:
            places = [key(file, i["pos"]["x"], i["pos"]["y"]) for i in fault["items"]]
            text = fault["description"]
            kind = fault["type"]
            if "root sheet cannot" in text:
                continue
            found[kind].append((places, text, fault['items'][0]['description']))

    # With a cross on one of several lines of one name the answer of KiCad depends on
    # the order in the file, so those nets are only compared by their connections.
    names = {net_of.get(p, p) for p in marked[0]}
    crosses = {net_of.get(p, p) for p in marked[1]}
    apart = names & crosses
    flagged = {net_of.get(p, p) for p in marked[2]}

    def same_net(place):
        """Our places on a net that has something at this point, on any sheet."""
        if place[1:] in {f[0][1:] for f in ours.get(RULES["label_dangling"][0], [])}:
            return ()
        nets_here = {net for p, net in net_of.items() if p[1:] == place[1:]}
        return {p for p, net in net_of.items() if net in nets_here}

    away = {place[1:] for place, net in net_of.items() if net in apart}
    ORDER = ("no_connect_connected", "power_pin_not_driven", "pin_not_driven", "isolated_pin_label")

    for kind, (name, how) in RULES.items():
        here, there = ours.get(name, []), found.get(kind, [])
        if kind in ORDER:
            here = [f for f in here if net_of.get(f[0]) not in apart and not (how == "point" and f[0][1:] in away)]
            there = [f for f in there if not any(net_of.get(p) in apart or (how == "point" and p[1:] in away) for p in f[0])]
        if kind == "net_not_bus_member":
            # A bus without any name KiCad only reports now and then.
            here = [f for f in here if not f[2].endswith("neither has the bus")]
            there = [f for f in there if "<NO NET>" not in f[1]]
        if kind == "pin_not_connected":
            # Whether a pin with a power flag counts as open also depends on the order.
            # Of power signs that only meet each other it picks any one.
            here = [f for f in here if f[2] not in ("GND", "VCC", "+5V")]
            there = [f for f in there if "#PWR" not in f[2]]
            there = [f for f in there if net_of.get(f[0][0]) not in flagged or net_of.get(f[0][0]) in {net_of.get(h[0]) for h in here}]
        if kind == "no_connect_connected" and away:
            points = {p[1:] for f in there for p in f[0]}
            here = [f for f in here if not f[2].endswith("inside its part") or f[0][1:] in points]
        if kind == "label_dangling":
            # Of the names that are on nothing at all KiCad picks any one.
            there = [([next((h[0] for h in here if h[0] in same_net(p)), p) for p in f[0]], *f[1:]) for f in there]
        if how == "place":
            a, b = {f[0] for f in here}, {f[0][0] for f in there}
        elif how == "point":
            # Of a cross KiCad may name the pin first.
            a = {f[0][1:] for f in here}
            b = {next((p for p in f[0] if p[1:] in a), f[0][0])[1:] for f in there}
        elif how == "net":
            a = {net_of.get(f[0], f[0]) for f in here}
            b = set()
            for places, *_ in there:
                b.add(next((net_of[p] for p in places if p in net_of), places[0]))
        elif how == "number":
            # KiCad reports these on the main sheet, at the beginning of the line.
            a, b = {len(here)}, {len(there)}
        elif how == "errors":
            a, b = {sum(f[1] == "error" for f in here)}, {len(there)}
        else:
            a, b = bool(here), bool(there)
        if a != b:
            wrong.append(f"{kind}: " + (f"KiCad {b}, here {a}" if how == "some" else f"only KiCad {sorted(b - a, key=str)[:3]}, only here {sorted(a - b, key=str)[:3]}"))
    for kind in set(found) - set(RULES) - LEFT_OUT:
        if kind not in PART_OF:
            wrong.append(f"{kind}: RIZZISTA does not know this rule")
        elif not ours.get(PART_OF[kind]):
            wrong.append(f"{kind}: only KiCad")
    counts = ", ".join(f"{len(v)} {k}" for k, v in sorted(found.items()) if k in RULES)
    return (f"FAIL {len(nets)} nets\n      " + "\n      ".join(wrong)) if wrong else f"PASS {len(theirs)} nets, {counts or 'no faults'}"


def main():
    with tempfile.TemporaryDirectory() as folder:
        if sys.argv[1:2] == ["--random"]:
            seed = int(sys.argv[3]) if len(sys.argv) > 3 else 1
            files = [make(Path(folder) / str(seed + n), seed + n) for n in range(int(sys.argv[2]))]
        else:
            files = [Path(a).resolve() for a in sys.argv[1:]]
        failed = 0
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            for file, result in zip(files, pool.map(judge, files)):
                failed += result.startswith("FAIL")
                print(f"{file.parent.name}/{file.name}: {result}", flush=True)
    print(f"{len(files)} projects, {failed} failed")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
