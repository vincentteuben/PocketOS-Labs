#!/usr/bin/env python3
"""Writes the board that belongs to examples/koper/blinking-lights.kicad_sch.

    draw_example_board.py OUT.kicad_pcb

KiCad has to fill the copper area afterwards (Edit, Fill All Zones). All figures
are drawn here from the measures in the names of the packages; nothing comes
from a library.
"""
import sys
import uuid

LEFT, TOP, WIDTH, HEIGHT = 100, 60, 56, 42
NETS = ["", "+5V", "GND", "Net-(D1-A)", "Net-(D1-K)", "Net-(D2-A)", "Net-(D2-K)", "Net-(Q1-B)", "Net-(Q2-B)"]
SMALL = ("Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal", "LED_THT:LED_D5.0mm",
         "Capacitor_THT:CP_Radial_D5.0mm_P2.00mm", "Package_TO_SOT_THT:TO-92_Inline",
         "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical")
out = []
number = 0


def ident():
    global number
    number += 1
    return str(uuid.uuid5(uuid.NAMESPACE_URL, f"rizzista-example-{number}"))


def line(kind, a, b, layer, width=0.12):
    return f'({kind}_line (start {a[0]:g} {a[1]:g}) (end {b[0]:g} {b[1]:g}) (stroke (width {width}) (type solid)) (layer "{layer}") (uuid "{ident()}"))'


def box(a, b, layer, width):
    c, d = (b[0], a[1]), (a[0], b[1])
    return [line("fp", p, q, layer, width) for p, q in ((a, c), (c, b), (b, d), (d, a))]


def circle(center, radius, layer, width):
    return [f'(fp_circle (center {center[0]:g} {center[1]:g}) (end {center[0] + radius:g} {center[1]:g}) (stroke (width {width}) (type solid)) (fill none) (layer "{layer}") (uuid "{ident()}"))']


def arc(a, middle, b, layer, width):
    return [f'(fp_arc (start {a[0]:g} {a[1]:g}) (mid {middle[0]:g} {middle[1]:g}) (end {b[0]:g} {b[1]:g}) (stroke (width {width}) (type solid)) (layer "{layer}") (uuid "{ident()}"))']


def text(value, at, layer="F.SilkS", size=1.0, mirror=False):
    out.append(f'(gr_text "{value}" (at {LEFT + at[0]:g} {TOP + at[1]:g} 0) (layer "{layer}") (uuid "{ident()}") (effects (font (size {size} {size}) (thickness {size * 0.15:g})){" (justify mirror)" if mirror else ""}))')


def pad(name, at, net, shape="circle", size=(1.6, 1.6), drill=0.8):
    return f'(pad "{name}" thru_hole {shape} (at {at[0]:g} {at[1]:g}) (size {size[0]} {size[1]}) (drill {drill}) (layers "*.Cu" "*.Mask") (remove_unused_layers no) (net {NETS.index(net)} "{net}") (uuid "{ident()}"))'


def part(library, name, value, at, name_at, value_at, pads, figures):
    """Every place is seen from the first pad; the part itself is never turned."""
    fields = "".join(f'(property "{key}" "{shown}" (at {place[0]:g} {place[1]:g} 0) (layer "{layer}") (uuid "{ident()}") (effects (font (size 1 1) (thickness 0.15))))'
                     for key, shown, place, layer in (("Reference", name, name_at, "F.SilkS"), ("Value", value, value_at, "F.SilkS")))
    out.append(f'(footprint "{library}" (layer "F.Cu") (uuid "{ident()}") (at {LEFT + at[0]:g} {TOP + at[1]:g}) {fields} (attr through_hole) {" ".join(figures)} {" ".join(pads)})')


def resistor(name, value, x, net):
    body = ((-1.25, 1.93), (1.25, 8.23))
    part(SMALL[0], name, value, (x, 6), (3.2, 4), (3.4, 6.2), [pad(1, (0, 0), "+5V"), pad(2, (0, 10.16), net)],
         box(*body, "F.SilkS", 0.15) + box(*body, "F.Fab", 0.1) + box((-1.5, -1.05), (1.5, 11.21), "F.CrtYd", 0.05) +
         [line("fp", (0, 1.04), (0, 1.93), "F.SilkS", 0.15), line("fp", (0, 8.23), (0, 9.12), "F.SilkS", 0.15)])


def light(name, value, x, value_x):
    # The cathode is below, at the flat side.
    part(SMALL[1], name, value, (x, 23.54), (4.6, -3), (value_x, -0.8),
         [pad(1, (0, 0), f"Net-({name}-K)", "rect", (1.8, 1.8), 0.9), pad(2, (0, -2.54), f"Net-({name}-A)", size=(1.8, 1.8), drill=0.9)],
         arc((-1.6, 1.2), (0, -4.2), (1.6, 1.2), "F.SilkS", 0.15) + [line("fp", (-1.6, 1.2), (1.6, 1.2), "F.SilkS", 0.15)] +
         circle((0, -1.27), 2.5, "F.Fab", 0.1) + circle((0, -1.27), 3.25, "F.CrtYd", 0.05))


def capacitor(name, value, x, side, plus, minus):
    part(SMALL[2], name, value, (x, 27), (side, -3.6), (side, 3.7), [pad(1, (0, 0), plus, "rect"), pad(2, (2 * side, 0), minus)],
         circle((side, 0), 2.6, "F.SilkS", 0.15) + circle((side, 0), 2.5, "F.Fab", 0.1) + circle((side, 0), 2.75, "F.CrtYd", 0.05) +
         [line("fp", (-2.6 * side - 0.4, -1.8), (-2.6 * side + 0.4, -1.8), "F.SilkS", 0.15), line("fp", (-2.6 * side, -2.2), (-2.6 * side, -1.4), "F.SilkS", 0.15)])


def transistor(name, x, side, collector, base):
    middle = 1.27 * side
    part(SMALL[3], name, "BC547B", (x, 33), (middle + 4 * side, 0), (middle, 3.4),
         [pad(1, (0, 0), collector, "rect", (1.05, 1.5), 0.75), pad(2, (middle, 0), base, "oval", (1.05, 1.5), 0.75), pad(3, (2 * middle, 0), "GND", "oval", (1.05, 1.5), 0.75)],
         arc((middle - 1.9, 1.75), (middle, -2.5), (middle + 1.9, 1.75), "F.SilkS", 0.15) + [line("fp", (middle - 1.9, 1.75), (middle + 1.9, 1.75), "F.SilkS", 0.15)] +
         circle((middle, 0), 2.4, "F.Fab", 0.1) + box((middle - 2.85, -2.75), (middle + 2.85, 2.05), "F.CrtYd", 0.05))


def track(layer, net, width, *points):
    for a, b in zip(points, points[1:]):
        out.append(f'(segment (start {LEFT + a[0]:g} {TOP + a[1]:g}) (end {LEFT + b[0]:g} {TOP + b[1]:g}) (width {width}) (layer "{layer}") (net {NETS.index(net)}) (uuid "{ident()}"))')


def edge(a, b):
    out.append(line("gr", (LEFT + a[0], TOP + a[1]), (LEFT + b[0], TOP + b[1]), "Edge.Cuts", 0.1))


def corner(a, middle, b):
    out.append(f'(gr_arc (start {LEFT + a[0]:g} {TOP + a[1]:g}) (mid {LEFT + middle[0]:g} {TOP + middle[1]:g}) (end {LEFT + b[0]:g} {TOP + b[1]:g}) (stroke (width 0.1) (type solid)) (layer "Edge.Cuts") (uuid "{ident()}"))')


resistor("R1", "330", 12, "Net-(D1-A)")
resistor("R2", "47k", 23, "Net-(Q2-B)")
resistor("R3", "47k", 33, "Net-(Q1-B)")
resistor("R4", "330", 44, "Net-(D2-A)")
light("D1", "red", 12, 4.9)
light("D2", "green", 44, 5.7)
capacitor("C1", "10u", 19, 1, "Net-(D1-K)", "Net-(Q2-B)")
capacitor("C2", "10u", 37, -1, "Net-(D2-K)", "Net-(Q1-B)")
transistor("Q1", 12, 1, "Net-(D1-K)", "Net-(Q1-B)")
transistor("Q2", 44, -1, "Net-(D2-K)", "Net-(Q2-B)")
part(SMALL[4], "J1", "5 V", (5, 19), (2.7, -2.7), (0, 5.2), [pad(1, (0, 0), "+5V", "rect", (1.7, 1.7), 1.0), pad(2, (0, 2.54), "GND", size=(1.7, 1.7), drill=1.0)],
     box((-1.33, -1.33), (1.33, 3.87), "F.SilkS", 0.15) + box((-1.27, -1.27), (1.27, 3.81), "F.Fab", 0.1) + box((-1.77, -1.77), (1.77, 4.31), "F.CrtYd", 0.05))

track("F.Cu", "+5V", 0.8, (5, 19), (5, 9), (8, 6), (12, 6), (23, 6), (33, 6), (44, 6))
for x, name, side in ((12, "D1", 1), (44, "D2", -1)):
    track("F.Cu", f"Net-({name}-A)", 0.5, (x, 16.16), (x, 21))
    track("F.Cu", f"Net-({name}-K)", 0.5, (x, 23.54), (x, 27), (x, 33))
    track("F.Cu", f"Net-({name}-K)", 0.5, (x, 27), (x + 7 * side, 27))
track("F.Cu", "Net-(Q2-B)", 0.4, (23, 16.16), (23, 25), (21, 27), (21, 29), (23.5, 31.5), (42.23, 31.5), (42.73, 32), (42.73, 33))
track("B.Cu", "Net-(Q1-B)", 0.4, (33, 16.16), (33, 25), (35, 27), (35, 28), (33.5, 29.5), (15.27, 29.5), (13.27, 31.5), (13.27, 33))

for hole, (x, y) in enumerate(((4, 4), (WIDTH - 4, 4), (4, HEIGHT - 4), (WIDTH - 4, HEIGHT - 4)), 1):
    out.append(f'(footprint "MountingHole:MountingHole_3.2mm_M3" (layer "F.Cu") (uuid "{ident()}") (at {LEFT + x} {TOP + y}) (property "Reference" "H{hole}" (at 0 -4 0) (layer "F.Fab") (hide yes) (uuid "{ident()}") (effects (font (size 1 1) (thickness 0.15)))) (attr board_only exclude_from_pos_files exclude_from_bom) '
               + " ".join(circle((0, 0), 3.2, "F.CrtYd", 0.05))
               + f' (pad "" np_thru_hole circle (at 0 0) (size 3.2 3.2) (drill 3.2) (layers "*.Cu" "*.Mask") (uuid "{ident()}")))')

R = 3
CUT = R * (1 - 0.5 ** 0.5)
edge((R, 0), (WIDTH - R, 0)), edge((WIDTH, R), (WIDTH, HEIGHT - R)), edge((WIDTH - R, HEIGHT), (R, HEIGHT)), edge((0, HEIGHT - R), (0, R))
corner((0, R), (CUT, CUT), (R, 0))
corner((WIDTH - R, 0), (WIDTH - CUT, CUT), (WIDTH, R))
corner((WIDTH, HEIGHT - R), (WIDTH - CUT, HEIGHT - CUT), (WIDTH - R, HEIGHT))
corner((R, HEIGHT), (CUT, HEIGHT - CUT), (0, HEIGHT - R))
text("+", (7.4, 19), size=1.2)
text("-", (7.4, 21.54), size=1.2)
text("BLINKING LIGHTS", (28, 38.6), size=1.6)
text("TEAM DUSHI", (28, 38.6), "B.SilkS", 1.6, True)

a, b, c, d = LEFT + 0.5, TOP + 0.5, LEFT + WIDTH - 0.5, TOP + HEIGHT - 0.5
zone = (f'(zone (net 2) (net_name "GND") (layer "B.Cu") (uuid "{ident()}") (hatch edge 0.5) (connect_pads (clearance 0.4)) (min_thickness 0.25) '
        f'(fill yes (thermal_gap 0.4) (thermal_bridge_width 0.6)) (polygon (pts (xy {a} {b}) (xy {c} {b}) (xy {c} {d}) (xy {a} {d}))))')
layers = ('(layers (0 "F.Cu" signal) (2 "B.Cu" signal) (5 "F.SilkS" user "F.Silkscreen") (7 "B.SilkS" user "B.Silkscreen") (1 "F.Mask" user) (3 "B.Mask" user) '
          '(25 "Edge.Cuts" user) (31 "F.CrtYd" user "F.Courtyard") (29 "B.CrtYd" user "B.Courtyard") (35 "F.Fab" user) (33 "B.Fab" user))')
nets = "\n".join(f'(net {i} "{n}")' for i, n in enumerate(NETS))
with open(sys.argv[1], "w") as file:
    file.write(f'(kicad_pcb (version 20241229) (generator "rizzista") (generator_version "0.4")\n(general (thickness 1.6))\n(paper "A4")\n'
               f'(title_block (title "Blinking lights") (date "2026-12-26") (rev "1") (company "Team Dushi") (comment 1 "Original example for RIZZISTA, MIT licence"))\n'
               f"{layers}\n(setup (pad_to_mask_clearance 0))\n{nets}\n" + "\n".join(out) + "\n" + zone + ")\n")
