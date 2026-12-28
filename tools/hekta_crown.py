#!/usr/bin/env python3
"""Compile the pinned original crown SVG's curves, not a bitmap, into KEHMRA calls.

Core uses KEHMRA path-only. This deliberately recognizes the canonical crown's
small SVG vocabulary and fails closed on a changed source; no generic SVG import.
"""
import math
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

def generate(source):
    root = ET.fromstring(source)
    ns = "{http://www.w3.org/2000/svg}"
    vb = list(map(float, root.attrib["viewBox"].split()))
    layer, = root.findall(ns + "g")
    group, = layer.findall(ns + "g")
    trans = re.fullmatch(r"translate\(([^,]+),([^,]+)\)", layer.attrib["transform"])
    mat = re.fullmatch(r"matrix\(([^)]+)\)", group.attrib["transform"])
    tx, ty = map(float, trans.groups())
    a, b, c, d, e, f = map(float, mat.group(1).split(","))
    assert math.isclose(math.hypot(a,b), math.hypot(c,d), rel_tol=1e-6)
    def lit(x):
        return f"{x:.9f}f"
    def xy(x, y):
        return lit(a*x+c*y+e+tx)+", "+lit(b*x+d*y+f+ty)
    result = ["#pragma once", "// Generated from PocketOS_crown.svg; retain cubic curves.",
              "inline void draw_crown( pocketos_graphics::native::Kehmra& v ) {",
              "    pocketos_graphics::native::KehmraPaint p;",
              f"    v.view_box( {', '.join(map(lit,vb))} );"]
    for shape in group:
        style = dict(pair.split(":",1) for pair in shape.attrib["style"].split(";") if pair)
        assert style["stroke"] == "none" and style["fill-opacity"] == "1"
        result.append(f'    p.fill = 0x{style["fill"][1:]}ffu;')
        if shape.tag == ns + "path":
            tokens = re.findall(r"[A-Za-z]|[-+]?(?:\d*\.\d+|\d+)(?:[eE][-+]?\d+)?", shape.attrib["d"])
            i=0
            x=y=0.
            cmd=""
            result.append("    v.begin_path();")
            while i < len(tokens):
                if tokens[i].isalpha():
                    cmd=tokens[i]
                    i+=1
                if cmd in ("z","Z"):
                    result.append("    v.close_path();")
                    cmd=""
                elif cmd == "M":
                    x,y=map(float,tokens[i:i+2])
                    i+=2
                    result.append("    v.move_to( "+xy(x,y)+" );")
                    cmd=""
                elif cmd in ("C","c"):
                    vals=list(map(float,tokens[i:i+6]))
                    i+=6
                    if cmd=="c":
                        vals=[v+(x if j%2==0 else y) for j,v in enumerate(vals)]
                    result.append("    v.cubic_to( "+", ".join(xy(*vals[j:j+2]) for j in (0,2,4))+" );")
                    x,y=vals[-2:]
                else:
                    raise ValueError(f"Unsupported SVG path command {cmd}")
            result.append("    v.draw_path( p );")
        elif shape.tag == ns + "circle":
            x,y,r=map(float,(shape.attrib[k] for k in ("cx","cy","r")))
            result.append("    v.circle( "+xy(x,y)+", "+lit(r*math.hypot(a,b))+", p );")
        else:
            raise ValueError("Unexpected crown element "+shape.tag)
    return "\n".join(result+["    v.reset_view_box();", "}", ""])

if __name__ == "__main__":
    Path(sys.argv[2]).write_text(generate(Path(sys.argv[1]).read_text()))
