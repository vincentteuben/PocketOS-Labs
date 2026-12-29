#!/usr/bin/env python3
"""Packs what Blender made for HELLYARD into src/apps/hellyard/pictures.bin.

    pack_hellyard_pictures.py <folder with sky.jpg works.jpg works.json, and a .jpg and a .json for each weapon and hero>

tools/blender/README.md tells how that folder is made.
"""
import json
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
MODELS = ("hailstorm", "rattler", "rocket", "bolt", "wrecker", "hangman", "banshee", "anvil")


def skin(shape):
    """The size, how many corners, triangles and glowing ones; the corners (place, place on the sheet); the triangles.
    The normals are only used here, to put the corners of a triangle in such an order that it looks outward."""
    given, order, corners, places = shape["corners"], [], [], {}
    most = max(abs(v) for c in given for v in c[:3]) * 1.0001
    whole = lambda n, low, top: max(low, min(top, round(n * top)))
    for c in given:
        corner = (*(whole(n / most, -32767, 32767) for n in c[:3]), *(whole(n, 0, 65535) for n in c[6:8]))
        order.append(places.setdefault(corner, len(corners)))
        if order[-1] == len(corners):
            corners.append(corner)
    faces = []
    for a, b, c in shape["faces"]:
        p, q, r = (given[i][:3] for i in (a, b, c))
        u, v = [y - x for x, y in zip(p, q)], [y - x for x, y in zip(p, r)]
        way = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        if sum(w * sum(given[i][3 + k] for i in (a, b, c)) for k, w in enumerate(way)) < 0:
            b, c = c, b
        face = (order[a], order[b], order[c])
        if len(set(face)) == 3:
            faces.append((not any(given[a][8:]), face))
    faces.sort(key=lambda f: f[0])
    out = struct.pack("<f3I", most, len(corners), len(faces), sum(not dull for dull, _ in faces))
    return out + b"".join(struct.pack("<3h2H", *c) for c in corners) + b"".join(struct.pack("<3H", *f) for _, f in faces)


def main():
    folder = Path(sys.argv[1])
    picture = lambda name: (folder / (name + ".jpg")).read_bytes()
    shape = lambda name: json.loads((folder / (name + ".json")).read_text())
    things = [picture("sky"), picture("works"), skin(shape("works")["works"])]
    for name in MODELS: # As pictures.cpp reads them.
        things += [picture(name), *(skin(part) for part in shape(name).values())]
    data = b"".join(struct.pack("<I", len(t)) + t for t in things)
    total = 2166136261
    for byte in data:
        total = (total ^ byte) * 16777619 & 0xffffffff
    data = b"HYP2" + struct.pack("<I", total) + data
    (ROOT / "src/apps/hellyard/pictures.bin").write_bytes(data)
    print("pictures.bin:", len(data), "bytes;", ", ".join(str(len(t)) for t in things))


if __name__ == "__main__":
    main()
