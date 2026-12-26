"""Makes small KiCad projects at random, for kicad_erc_test.py.

Lines, names, power signs, crosses, buses and sheets inside sheets, with every kind
of pin, so that nearly every rule of the electrical check gets something to find.
"""
import random
import uuid

G = 2.54
TYPES = ["input", "output", "bidirectional", "tri_state", "passive", "free", "unspecified", "power_in", "power_out",
         "open_collector", "open_emitter", "no_connect"]
COMMON = ["passive"] * 8 + ["input"] * 4 + ["output"] * 2 + ["power_in", "power_out"]
SMALL = "(effects (font (size 1.27 1.27)))"
NAMES = ["A", "B", "OUT", "out", "CLK", "VCC", "D0", "D1", "D2", "X{slash}Y"]
POWER = ["VCC", "GND", "+5V"]
BUSES = ["D[0..2]", "Q[0..2]", "M{CLK A}", "{A B}"]


class Sheet:
    def __init__(self, rng, ident, path, version):
        self.rng, self.ident, self.path, self.version = rng, ident, path, version
        self.items, self.library = [], {}
        self.inside = []  # Names of the hierarchical labels.

    def new(self):
        return str(uuid.UUID(int=self.rng.getrandbits(128), version=4))

    def part(self, kind, x, y, reference, value=None, hidden=False):
        """One pin at (x, y); a power sign has its value as name."""
        power = kind in POWER or kind == "PWR_FLAG"
        name = kind + ("_h" if hidden else "")
        pin = "power_out" if kind == "PWR_FLAG" else "power_in" if power else kind
        hide = "hide" if hidden or kind in POWER else ""
        self.library[name] = (f'(symbol "T:{name}" {"(power)" if power else ""} (in_bom yes) (on_board yes) (property "Reference" "U" (at 0 2 0) {SMALL}) '
                              f'(property "Value" "{name}" (at 0 4 0) {SMALL}) (symbol "{name}_1_1" (pin {pin} line (at 0 0 0) '
                              f'(length {0 if power else G}) {hide} (name "{kind.upper()}" {SMALL}) (number "1" {SMALL}))))')
        self.items.append(f'(symbol (lib_id "T:{name}") (at {x * G:.4f} {y * G:.4f} 0) (unit 1) (in_bom yes) (on_board yes) (dnp no) (uuid "{self.new()}") '
                          f'(property "Reference" "{reference}" (at 0 0 0) {SMALL}) (property "Value" "{value or name}" (at 0 0 0) {SMALL}) '
                          f'(instances (project "main" (path "{self.path}" (reference "{reference}") (unit 1)))))')

    def line(self, a, b, kind="wire"):
        self.items.append(f'({kind} (pts (xy {a[0] * G:.4f} {a[1] * G:.4f}) (xy {b[0] * G:.4f} {b[1] * G:.4f})) (stroke (width 0) (type default)) (uuid "{self.new()}"))')

    def label(self, name, x, y, kind="label"):
        shape = "" if kind == "label" else "(shape input)"
        if kind == "hierarchical_label":
            self.inside.append(name)
        self.items.append(f'({kind} "{name}" {shape} (at {x * G:.4f} {y * G:.4f} 0) (effects (font (size 1.27 1.27)) (justify left)) (uuid "{self.new()}"))')

    def cross(self, x, y):
        self.items.append(f'(no_connect (at {x * G:.4f} {y * G:.4f}) (uuid "{self.new()}"))')

    def entry(self, x, y):
        self.items.append(f'(bus_entry (at {x * G:.4f} {y * G:.4f}) (size {G} {G}) (stroke (width 0) (type default)) (uuid "{self.new()}"))')

    def text(self, main):
        table = '(sheet_instances (path "/" (page "1")))' if main else ""
        return (f'(kicad_sch (version {self.version}) (generator random) (uuid "{self.ident}") (paper "A0") (lib_symbols {" ".join(self.library.values())})\n'
                + "\n".join(self.items) + f"\n{table})\n")


def fill(sheet, count, first):
    """Puts (count) small circuits side by side."""
    rng = sheet.rng
    number = first
    for n in range(count):
        x, y = 6 + 12 * (n % 10), 8 + 26 * (n // 10)
        if rng.random() < 0.14:
            # A bus with a few of its lines.
            name = rng.choice(BUSES)
            sheet.line((x, y), (x, y + 12), "bus")
            if rng.random() < 0.9:
                sheet.label(name, x, y, rng.choice(["label", "label", "global_label", "hierarchical_label"] if sheet.path.count("/") > 1 else ["label", "global_label"]))
            members = {"D[0..2]": ["D0", "D1", "D2"], "Q[0..2]": ["Q0", "Q1", "Q2"], "M{CLK A}": ["M.CLK", "M.A"], "{A B}": ["A", "B"]}[name]
            for k, member in enumerate(members):
                sheet.entry(x, y + 2 + 3 * k)
                sheet.line((x + 1, y + 3 + 3 * k), (x + 5, y + 3 + 3 * k))
                sheet.label(member, x + 3, y + 3 + 3 * k)
                if rng.random() < 0.9:
                    number += 1
                    sheet.part(rng.choice(COMMON), x + 5, y + 3 + 3 * k, f"U{number}")
            continue

        places = [(x, y + 3 * k) for k in range(rng.choice([1, 1, 2, 2, 2, 3, 4]))]
        for a, b in zip(places, places[1:]):
            sheet.line(a, b)
        if rng.random() < 0.2:
            sheet.line(places[-1], (x + 4, places[-1][1]))
            if rng.random() < 0.7:
                places.append((x + 4, places[-1][1]))
        power = rng.choice(POWER)
        crossed = False
        for px, py in places:
            choice = rng.random()
            if choice < 0.62:
                number += 1
                kind = rng.choice(COMMON if rng.random() < 0.8 else TYPES[:-1] if crossed else TYPES)
                sheet.part(kind, px, py, f"U{number}", hidden=rng.random() < 0.05)
            elif choice < 0.72:
                number += 1
                value = power
                sheet.part(value, px, py, f"#PWR0{number}", value=value)
            elif choice < 0.75:
                number += 1
                sheet.part("PWR_FLAG", px, py, f"#FLG0{number}")
            elif choice < 0.88:
                sheet.label(rng.choice(NAMES), px, py)
            elif choice < 0.92:
                sheet.label(rng.choice(NAMES), px, py, "global_label")
            elif choice < 0.95 and sheet.path.count("/") > 1:
                sheet.label(rng.choice(NAMES), px, py, "hierarchical_label")
            elif choice < 0.98:
                crossed = True
                sheet.cross(px, py)
    return number


def make(folder, seed):
    """Writes main.kicad_sch and its sheets into (folder) and returns the first."""
    rng = random.Random(seed)
    folder.mkdir(parents=True)
    version = rng.choice(["20230121", "20231120", "20250114"])
    root = Sheet(rng, str(uuid.UUID(int=rng.getrandbits(128), version=4)), "", version)
    root.path = "/" + root.ident
    number = fill(root, rng.randint(4, 24), 0)
    for k in range(rng.choice([0, 1, 1, 2])):
        ident = root.new()
        child = Sheet(rng, root.new(), f"{root.path}/{ident}", version)
        number = fill(child, rng.randint(4, 20), number)
        x, y = 20 + 40 * k, 110
        pins = []
        for i, name in enumerate(sorted(set(child.inside)) + (["LOST"] if rng.random() < 0.1 else [])):
            if rng.random() < 0.05:
                continue
            at = y + 2 + 4 * i
            pins.append(f'(pin "{name}" input (at {x * G:.4f} {at * G:.4f} 180) {SMALL} (uuid "{root.new()}"))')
            bus = name in BUSES
            # A pin without a line and a name of the same spelling confuse KiCad.
            if name != "LOST" or rng.random() < 0.5:
                root.line((x, at), (x - 5, at), "bus" if bus else "wire")
                if bus:
                    # Names that do not fit on each other are their own fault here.
                    root.label(rng.choice(BUSES[:2]) if name in BUSES[:2] else name, x - 5, at)
                elif not bus and rng.random() < 0.5:
                    root.label(rng.choice(NAMES), x - 5, at)
                elif not bus and rng.random() < 0.8:
                    number += 1
                    root.part(rng.choice(COMMON), x - 5, at, f"U{number}")
        size = f"(size {20 * G:.4f} {60 * G:.4f})"
        root.items.append(f'(sheet (at {x * G:.4f} {y * G:.4f}) {size} (stroke (width 0) (type solid)) (fill (color 0 0 0 0)) (uuid "{ident}") '
                          f'(property "Sheetname" "S{k}" (at 0 0 0) {SMALL}) (property "Sheetfile" "sheet{k}.kicad_sch" (at 0 0 0) {SMALL}) {" ".join(pins)} '
                          f'(instances (project "main" (path "{root.path}" (page "{k + 2}")))))')
        (folder / f"sheet{k}.kicad_sch").write_text(child.text(False))
    first = folder / "main.kicad_sch"
    first.write_text(root.text(True))
    return first
