"""The four weapons. Each is made twice from the same lines: once with every edge round, to look at, and once with few
   triangles, for the game. What the light does on the first is painted on the second.
   weapons.py look <weapon> <out.png> [side]        a picture from the eyes of the player, or from the left
   weapons.py bake <weapon> <out> <size> <samples>  out.npy (the paint) and out.json (the triangles)
   In metres, as in shapes.cpp: x right, y up, z where it shoots."""
import sys, math, json, time, os
import bpy, bmesh, numpy as np
from mathutils import Vector, Matrix
MODE, NAME = sys.argv[1], sys.argv[2]; del sys.argv[2]; OUT = sys.argv[2]
P = lambda x, y, z: Vector((x, z, y))     # From the game to Blender.
bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene

class Part:
    """Gathers one object; `fine` decides how many sides round things get."""
    def __init__(self, fine): self.fine = fine; self.v = []; self.f = []; self.m = []; self.names = []; self.sharp = []
    def mat(self, name): self.now = self.names.index(name) if name in self.names else (self.names.append(name) or len(self.names) - 1)
    def add(self, v, f, sharp=False):
        o = len(self.v); self.v += v
        for q in f: self.f.append([i + o for i in q]); self.m.append(self.now); self.sharp.append(sharp)
    def turned(self, a, b, rings, low=12, start=0., high=64, hollow=False, caps=True):
        n = high if self.fine else low; a, b = Vector(a), Vector(b); ax = b - a; L = ax.length; ax = ax / L
        sd = ax.cross(Vector((0, 1, 0)) if abs(ax.y) < .9 else Vector((1, 0, 0))).normalized(); ov = ax.cross(sd); v, f = [], []
        for at, r in rings:
            for i in range(n): t = i * math.tau / n + start; v.append(P(*(a + ax * (at * L) + (sd * math.cos(t) + ov * math.sin(t)) * r)))
        for k in range(len(rings) - 1):
            for i in range(n): j = (i + 1) % n; f.append([k * n + i, k * n + j, (k + 1) * n + j, (k + 1) * n + i])
        if caps:
            if rings[0][1] > 0: f.append(list(range(n))[::-1])
            if rings[-1][1] > 0: f.append([(len(rings) - 1) * n + i for i in range(n)])
        self.add(v, f)
    def plate(self, outline, x0, x1, round=.004, belly=0.):
        """A flat shape (z, y), thick in x. The fine one has round edges and may be thicker in its middle."""
        k = 5 if self.fine else 1; n = len(outline); c = Vector((sum(p[0] for p in outline) / n, sum(p[1] for p in outline) / n)); pts = [Vector(p) for p in outline]; v, f = [], []
        area = sum(pts[i].x * pts[(i + 1) % n].y - pts[(i + 1) % n].x * pts[i].y for i in range(n)); sg = 1 if area > 0 else -1; ins = []
        for i in range(n):
            a, b, d = pts[i - 1], pts[i], pts[(i + 1) % n]; e, g = (b - a).normalized(), (d - b).normalized(); w = (Vector((-e.y, e.x)) + Vector((-g.y, g.x))) * sg; w = w / max(.35, w.length_squared) * 2 if w.length > 1e-6 else Vector((0, 0)); ins.append(w * .5 * 1.0)
        rows = []
        for i in range(k + 1): t = i / k * math.pi / 2; rows.append((x0 + round * (1 - math.sin(t)), round * (1 - math.cos(t))))
        rows = [(x0 + round * (1 - math.sin(i / k * math.pi / 2)), round * (1 - math.cos(i / k * math.pi / 2))) for i in range(k, -1, -1)]
        rows += [(x0 + x1 - x, d) for x, d in rows[::-1]]
        for x, d in rows:
            for p, w in zip(pts, ins): q = p + w * d; v.append(P(x, q.y, q.x))
        for r in range(len(rows) - 1):
            for i in range(n): j = (i + 1) % n; f.append([r * n + i, r * n + j, (r + 1) * n + j, (r + 1) * n + i])
        f.append(list(range(n))[::-1]); f.append([(len(rows) - 1) * n + i for i in range(n)]); self.add(v, f)
    def pipe(self, pts, r, low=6):
        n = 20 if self.fine else low; v, f = [], []; pts = [Vector(p) for p in (smooth(pts, 5) if self.fine else pts)]; sd = None
        for i, p in enumerate(pts):
            w = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
            if sd is None: sd = w.cross(Vector((1, 0, 0))).normalized()
            sd = (sd - w * sd.dot(w)).normalized(); ov = w.cross(sd)
            for k in range(n): t = k * math.tau / n; v.append(P(*(p + (sd * math.cos(t) + ov * math.sin(t)) * r)))
            if i:
                for k in range(n): j = (k + 1) % n; o = i * n; f.append([o - n + k, o - n + j, o + j, o + k])
        self.add(v, f)
    def box(self, m, h, round=.002): self.plate([(m[2] - h[2], m[1] - h[1]), (m[2] + h[2], m[1] - h[1]), (m[2] + h[2], m[1] + h[1]), (m[2] - h[2], m[1] + h[1])], m[0] - h[0], m[0] + h[0], min(round, min(h) * .8))
    def build(self, name):
        me = bpy.data.meshes.new(name); me.from_pydata(self.v, [], self.f); me.update()
        for q, m in zip(me.polygons, self.m): q.material_index = m
        bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        if not self.fine: bmesh.ops.triangulate(bm, faces=[q for q in bm.faces if len(q.verts) > 3])
        bm.to_mesh(me); bm.free(); me.shade_smooth(); me.set_sharp_from_angle(angle=.62 if self.fine else .9)
        o = bpy.data.objects.new(name, me); s.collection.objects.link(o)
        for m in self.names: me.materials.append(material(m))
        return o

def smooth(p, k):
    out = []
    for i in range(len(p) - 1):
        a, b, c, d = (Vector(p[max(0, i - 1)]), Vector(p[i]), Vector(p[i + 1]), Vector(p[min(len(p) - 1, i + 2)]))
        for j in range(k): t = j / k; out.append(((2 * b) + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3) * .5)
    return [tuple(v) for v in out] + [tuple(p[-1])]
def ring(p, k): # A closed line, made round.
    n = len(p); out = []
    for i in range(n):
        a, b, c, d = Vector(p[i - 1]), Vector(p[i]), Vector(p[(i + 1) % n]), Vector(p[(i + 2) % n])
        for j in range(k): t = j / k; out.append(tuple(((2 * b) + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3) * .5))
    return out

RECEIVER = [(-.108, .014), (-.112, .046), (-.098, .076), (-.066, .092), (-.02, .099), (.035, .098), (.088, .094), (.112, .088), (.116, .056), (.112, .022), (.06, .010), (-.02, .006), (-.075, .006)]
STOCK = [(-.10, .070), (-.105, .020), (-.135, -.010), (-.158, -.030), (-.182, -.026), (-.196, -.006), (-.25, -.018), (-.33, -.046), (-.412, -.070), (-.418, -.01), (-.412, .050), (-.33, .054), (-.25, .057), (-.20, .054), (-.165, .060), (-.13, .072)]
PAD = [(-.410, .053), (-.412, -.073), (-.436, -.080), (-.444, -.02), (-.438, .056)]

def hailstorm(fine):
    p = Part(fine)
    for x in (-.0215, .0215):
        p.mat("blued"); p.turned((x, .062, .085), (x, .062, .745), [(0, .0225), (.05, .0225), (.065, .0205), (.90, .0188), (.905, .0222), (.985, .0225), (1, .0205), (1.0, .0150), (.93, .0148)], 12 if not fine else 0, math.pi / 12, caps=False)
        p.mat("black"); p.turned((x, .062, .698), (x, .062, .701), [(0, .0149), (1, .0149)], 8)
        if fine:
            p.mat("worn")
            for k in range(3): p.turned((x, .062, .690 + .012 * k), (x, .062, .694 + .012 * k), [(0, .0216), (.2, .0229), (.8, .0229), (1, .0216)], 12)
    # The rib and its bead.
    p.mat("blued"); p.box((0, .083, .56), (.0065, .0045, .165), .0012)
    if fine:
        for i in range(34): p.mat("blued"); p.box((0, .0884, .405 + .0095 * i), (.006, .0012, .0028), .0006)
    p.mat("gold"); p.turned((0, .086, .712), (0, .0965, .712), [(0, .004), (.45, .0035), (.6, .0058), (.85, .0055), (1, .0018)], 6)
    # A shield against the heat, with slots.
    n = 40 if fine else 7; m = 121 if fine else 2; pts = []
    for i in range(n + 1):
        t = -.30 + (math.pi + .60) * i / n; x, y = math.cos(t), math.sin(t); r = 1 / (abs(x) ** 2.6 + abs(y) ** 2.6) ** (1 / 2.6); pts.append((-x * r * .0485, .060 + y * r * .0305))
    v, f = [], []
    for k in range(m):
        for x, y in pts: v.append(P(x, y, .128 + .262 * k / (m - 1)))
    def slot(i, k):
        if not fine: return False
        a = (i + .5) / n * 5 - .5; row = round(a); z = (k + .5) / (m - 1) * 7.5 + (.5 if row % 2 else 0); c = z - math.floor(z) - .5
        return 0 <= row <= 4 and abs(a - row) < .27 and abs(c) < .33 and not (abs(a - row) > .16 and abs(c) > .27) and .4 < z < 7.6
    for k in range(m - 1):
        for i in range(n):
            if not slot(i, k): o = k * (n + 1) + i; f.append([o, o + 1, o + n + 2, o + n + 1])
    p.mat("shield"); p.add(v, f)
    # The tube for the shells, its cap, and the clamp that holds all of it.
    p.mat("blued"); p.turned((0, .027, .10), (0, .027, .640), [(0, .0165), (1, .0165)], 10, caps=False)
    p.mat("worn"); cap = [(0, .0190), (.10, .0205), (.62, .0205), (.70, .0185), (.92, .0165), (1, .0100)]; p.turned((0, .027, .636), (0, .027, .684), cap, 12)
    if fine:
        for i in range(40): t = i * math.tau / 40; p.turned((math.cos(t) * .0205, .027 + math.sin(t) * .0205, .642), (math.cos(t) * .0205, .027 + math.sin(t) * .0205, .663), [(0, .0004), (.08, .0011), (.92, .0011), (1, .0004)], high=6)
    p.mat("worn"); p.plate([(.604, .008), (.628, .008), (.628, .084), (.604, .084)], -.0455, .0455, .008)
    if fine:
        for x in (-.0455, .0455): p.mat("gold"); p.turned((x * .985, .045, .616), (x * 1.045, .045, .616), [(0, .0062), (.7, .0062), (1, .0045)])
    # The engraved housing.
    p.mat("engraved"); p.plate(ring(RECEIVER, 6 if fine else 2), -.0355, .0355, .0075 if fine else .006)
    p.mat("blued"); p.plate([(-.062, .092), (-.075, .108), (-.052, .1125), (-.012, .108), (.006, .098)], -.0085, .0085, .0025)
    if fine:
        for i in range(9): p.box((0, .1105 - .0004 * i, -.066 + .0045 * i), (.0075, .0016, .0011), .0005)
    for x in (-1, 1):
        if fine:
            for z, y in ((-.083, .030), (.094, .034), (.094, .076), (-.083, .066)):
                p.mat("worn"); p.turned((x * .0345, y, z), (x * .0372, y, z), [(0, .0062), (.6, .0062), (1, .0048)]); p.mat("black"); p.box((x * .0371, y, z), (.0004, .0008, .0044), .0002)
    # The other side: where the empty shells come out.
    if fine: p.mat("black"); p.box((.0352, .062, .03), (.0012, .0135, .040), .001); p.mat("worn"); p.box((.0354, .060, .012), (.0014, .009, .018), .001)
    # Five shells on its side, in leather.
    p.mat("leather"); p.plate([(-.066, .036), (.076, .036), (.076, .066), (-.066, .066)], -.0465, -.0345, .003)
    for i in range(5):
        z = -.051 + .028 * i
        if fine: p.mat("leather"); p.turned((-.0505, .040, z), (-.0505, .063, z), [(0, .0128), (.1, .0134), (.9, .0134), (1, .0128)])
        p.mat("shell"); p.turned((-.0505, .030, z), (-.0505, .0895, z), [(0, .0118), (.9, .0118), (.97, .0108), (1, .0085)], 8)
        p.mat("brass"); p.turned((-.0505, .012, z), (-.0505, .032, z), [(0, .0118), (.06, .0136), (.16, .0136), (.22, .0122), (1, .0122)] if fine else [(0, .0132), (.2, .0132), (1, .0122)], 8)
    # Wood, and the pad behind it.
    p.mat("wood"); p.plate(ring(STOCK, 6 if fine else 2), -.0235, .0235, .016 if fine else .012)
    p.mat("rubber"); p.plate(ring(PAD, 4 if fine else 2), -.0245, .0245, .007)
    p.mat("gold"); p.plate([(-.4035, .055), (-.4035, -.0725), (-.4115, -.0745), (-.4115, .055)], -.0246, .0246, .003)
    if fine:
        for x in (-1, 1): p.mat("gold"); p.turned((x * .022, .012, -.300), (x * .0243, .012, -.300), [(0, .0125), (.8, .0125), (1, .0115)])
    # Trigger and guard.
    p.mat("blued"); p.pipe([(0, .010, .052), (0, -.016, .046), (0, -.034, .020), (0, -.035, -.022), (0, -.020, -.052), (0, .006, -.074)], .0042, 5)
    p.mat("gold"); p.pipe([(0, .012, .006), (0, -.008, .010), (0, -.020, .001)], .0036, 4)
    return p

def pump(fine):
    p = Part(fine); p.mat("wood2"); r = [(0, .0235), (.02, .029), (.05, .0325)]; n = 7
    for i in range(n): a = .10 + .8 * i / n; w = .8 / n; r += [(a, .0345), (a + w * .55, .0345), (a + w * .64, .0302), (a + w * .92, .0302)]
    r += [(.93, .0345), (.97, .031), (1, .0235)]
    p.turned((0, .026, .262), (0, .026, .478), r if fine else [r[0], r[2]] + r[3:-3] + [r[-3], r[-1]], 10)
    if fine: p.mat("worn"); p.turned((0, .026, .258), (0, .026, .264), [(0, .024), (.2, .0265), (.8, .0265), (1, .024)]); p.turned((0, .026, .476), (0, .026, .482), [(0, .024), (.2, .0265), (.8, .0265), (1, .024)])
    return p

# -- The Rattler: a motor that turns six barrels.
def rattler(fine):
    p = Part(fine); C = (0, .03)
    ring_ = lambda z0, z1, rr, low=16: p.turned((0, .03, z0), (0, .03, z1), rr, low)
    p.mat("gunmetal"); ring_(-.222, .162, [(0, .030), (.03, .050), (.07, .060), (.28, .0625), (.285, .0555), (.36, .0555), (.365, .066), (.86, .066), (.90, .060), (1, .058)])
    p.mat("orange"); ring_(.098, .152, [(0, .0660), (.08, .0705), (.92, .0705), (1, .0660)])
    if fine:
        for i in range(12): # Slots for the air, bolts, and cuts that let the heat out.
            t = i * math.tau / 12; c, d = math.cos(t), math.sin(t)
            p.mat("black"); p.turned((c * .0560, .03 + d * .0560, -.112), (c * .0560, .03 + d * .0560, -.086), [(0, .0075), (1, .0075)], high=10)
            p.mat("worn"); p.turned((c * .064, .03 + d * .064, .080), (c * .0695, .03 + d * .0695, .080), [(0, .0062), (.6, .0062), (1, .0045)], high=6)
        for i in range(30): t = i * math.tau / 30; c, d = math.cos(t), math.sin(t); p.mat("gunmetal"); p.turned((c * .0665, .03 + d * .0665, -.065), (c * .0665, .03 + d * .0665, .055), [(0, .0006), (.04, .0030), (.96, .0030), (1, .0006)], high=8)
        for z in (-.070, .062): p.mat("worn"); ring_(z, z + .008, [(0, .066), (.2, .0692), (.8, .0692), (1, .066)])
    # The bridge on top, its handle, and the small screen.
    p.mat("gunmetal"); p.plate([(-.152, .088), (-.140, .112), (.090, .112), (.112, .088)], -.030, .030, .006)
    p.mat("worn"); p.pipe([(0, .108, -.114), (0, .146, -.109), (0, .166, -.082), (0, .168, -.05), (0, .168, .02), (0, .162, .046), (0, .142, .064), (0, .108, .070)], .0085, 6)
    g = [(0, .0105)]
    for i in range(9): a = .03 + .105 * i; g += [(a, .0150), (a + .075, .0150), (a + .082, .0122), (a + .098, .0122)]
    p.mat("rubber"); p.turned((0, .168, -.076), (0, .168, .036), g + [(1, .0105)] if fine else [(0, .012), (.04, .0150), (.96, .0150), (1, .012)], 8)
    p.mat("gunmetal"); p.box((.019, .122, -.036), (.0195, .013, .030), .004); p.mat("glow_green"); p.box((.019, .1352, -.036), (.0150, .0008, .0215), .0004)
    if fine:
        p.mat("black")
        for i in range(6): p.box((.019 - .0125 + .005 * i, .1362, -.050 + .0030 * (i * 7 % 5)), (.0014, .0004, .003 + .0020 * (i * 5 % 4)), .0001)
    # The drum with its bullets, and the belt.
    d = [(0, .040), (.03, .070), (.07, .079), (.30, .080), (.31, .0745), (.36, .0745), (.37, .080), (.63, .080), (.64, .0745), (.69, .0745), (.70, .080), (.93, .079), (.97, .070), (1, .040)]
    p.mat("olive"); p.turned((-.085, -.075, -.03), (.085, -.075, -.03), d if fine else [d[0], d[2], d[-3], d[-1]], 16)
    p.mat("yellow"); p.turned((-.011, -.075, -.03), (.011, -.075, -.03), [(0, .0800), (.1, .0818), (.9, .0818), (1, .0800)], 16)
    p.mat("worn"); p.turned((-.096, -.075, -.03), (-.082, -.075, -.03), [(0, .010), (.15, .020), (.5, .026), (1, .030)], 10)
    if fine:
        for i in range(8): t = i * math.tau / 8; p.mat("worn"); p.turned((-.0865, -.075 + .056 * math.sin(t), -.03 + .056 * math.cos(t)), (-.0800, -.075 + .056 * math.sin(t), -.03 + .056 * math.cos(t)), [(0, .0042), (.4, .0056), (1, .0056)], high=6)
    for i in range(12):
        t = i / 11; a = -2.45 + t * 2.6; x, y = -.064 - .034 * math.cos(a * .9), -.03 + .062 * math.sin(a) + .035 * t
        p.mat("brass"); p.turned((x, y, -.047), (x, y, .026), [(0, .0060), (.03, .0084), (.09, .0084), (.11, .0066), (.15, .0078), (.80, .0074), (.90, .0056), (1, .0056)] if fine else [(0, .0080), (.85, .0074), (1, .0056)], 6, caps=True)
        p.mat("copper"); p.turned((x, y, .026), (x, y, .052), [(0, .0054), (.35, .0050), (.75, .0028), (1, .0004)] if fine else [(0, .0054), (.6, .0036), (1, .0004)], 6)
        p.mat("gunmetal"); p.box((x, y, -.012), (.0104, .0092, .0062), .003)
    # The end: a grip, a red button and cables.
    p.mat("rubber"); p.plate(ring([(-.246, -.008), (-.196, -.010), (-.205, -.060), (-.218, -.114), (-.262, -.110), (-.254, -.060)], 4 if fine else 1), -.0190, .0190, .009)
    p.mat("red"); p.box((0, -.026, -.189), (.0062, .012, .006), .002)
    p.mat("rubber"); p.pipe([(-.040, .060, -.176), (-.074, .072, -.135), (-.082, .052, -.070), (-.070, .034, -.010)], .0085, 6)
    p.mat("red"); p.pipe([(-.030, .078, -.170), (-.060, .100, -.115), (-.066, .090, -.040), (-.052, .080, .030)], .0052, 5); p.mat("yellow"); p.pipe([(-.020, .086, -.168), (-.046, .110, -.105), (-.052, .102, -.030), (-.042, .090, .040)], .0040, 5)
    if fine:
        for q in ((-.080, .058, -.085), (-.062, .096, -.075)): p.mat("worn"); p.turned((q[0], q[1], q[2] - .006), (q[0], q[1], q[2] + .006), [(0, .0100), (.2, .0112), (.8, .0112), (1, .0100)])
    return p
def barrels(fine):
    p = Part(fine)
    for i in range(6):
        t = i * math.tau / 6; x, y = math.cos(t) * .036, math.sin(t) * .036
        p.mat("blued"); p.turned((x, y, .140), (x, y, .662), [(0, .0125), (.90, .0116), (.905, .0142), (.985, .0142), (1, .0125), (1, .0080), (.94, .0078)] if fine else [(0, .0125), (.90, .0116), (.905, .0142), (1, .0136), (1, .0080), (.95, .0078)], 8, caps=False)
        p.mat("black"); p.turned((x, y, .634), (x, y, .637), [(0, .0079), (1, .0079)], 6)
    for z, r in ((.160, .054), (.372, .053), (.592, .0545)):
        p.mat("worn"); p.turned((0, 0, z), (0, 0, z + .022), [(0, r - .006), (.18, r), (.82, r), (1, r - .006)], 16)
        if fine:
            for i in range(6): t = (i + .5) * math.tau / 6; p.mat("gold"); p.turned((math.cos(t) * (r - .003), math.sin(t) * (r - .003), z + .011), (math.cos(t) * (r + .0024), math.sin(t) * (r + .0024), z + .011), [(0, .0058), (.6, .0058), (1, .0042)], high=6)
    p.mat("gunmetal"); p.turned((0, 0, .15), (0, 0, .640), [(0, .013), (1, .013)], 8, caps=False); p.mat("orange"); p.turned((0, 0, .628), (0, 0, .672), [(0, .0195), (.55, .0180), (.85, .0100), (1, .0030)], 10)
    return p

# -- The Rocket: a pipe over the shoulder.
def rocket(fine):
    p = Part(fine); turned = lambda z0, z1, rr, low=16, **k: p.turned((0, .07, z0), (0, .07, z1), rr, low, **k)
    p.mat("olive"); turned(-.40, .522, [(0, .078), (.0, .0885), (.025, .0905), (.10, .0625), (.12, .0585), (.945, .0585), (.95, .0660), (.99, .0685), (1, .0655), (1, .0540), (.85, .0532)], caps=False)
    p.mat("black"); turned(.385, .388, [(0, .0533), (1, .0533)], 12); turned(-.399, -.380, [(0, .079), (1, .052)], 12)
    for z in (-.245, -.022, .332): p.mat("gunmetal"); turned(z, z + .030, [(0, .0580), (.12, .0640), (.88, .0640), (1, .0580)])
    p.mat("yellow"); turned(.388, .412, [(0, .0580), (.06, .0592), (.94, .0592), (1, .0580)]); turned(.424, .432, [(0, .0580), (.1, .0592), (.9, .0592), (1, .0580)])
    if fine:
        for z in (-.245, -.022, .332): p.mat("worn"); p.box((-.062, .07, z + .015), (.0075, .012, .010), .002); p.turned((-.0715, .07, z + .015), (-.0660, .07, z + .015), [(0, .0040), (.4, .0056), (1, .0056)], high=6)
    # The shield with its holes.
    n = 64 if fine else 16; m = 140 if fine else 2; v, f = [], []
    for k in range(m):
        z = .040 + .262 * k / (m - 1); e = min(k, m - 1 - k) / 4; r = .0672 - (.004 * max(0, 1 - e) if fine else 0)
        for i in range(n): t = i * math.tau / n; v.append(P(math.cos(t) * r, .07 + math.sin(t) * r, z))
    for k in range(m - 1):
        for i in range(n):
            a = (i + .5) / n * 12; q = (k + .5) / (m - 1) * 7; row = math.floor(q); da = (a + .5 * (row % 2)) % 1 - .5; dz = q % 1 - .5
            if fine and 0 < row < 6 and (da * .0352) ** 2 + (dz * .0374) ** 2 < .0118 ** 2: continue
            o = k * n; j = (i + 1) % n; f.append([o + i, o + j, o + n + j, o + n + i])
    p.mat("gunmetal"); p.add(v, f)
    # The sight and its red eye.
    p.mat("worn"); p.box((-.022, .132, 0), (.010, .008, .036), .002); p.mat("gunmetal"); p.plate([(-.066, .140), (-.066, .172), (-.052, .182), (.050, .182), (.064, .172), (.064, .140)], -.050, -.007, .006)
    p.mat("black"); p.turned((-.0285, .162, .062), (-.0285, .162, .080), [(0, .0150), (.85, .0172), (1, .0165), (1, .0135)], 12, caps=False); p.mat("glow_red"); p.turned((-.0285, .162, .074), (-.0285, .162, .078), [(0, .0140), (1, .0100)], 10)
    p.mat("black"); p.turned((-.0285, .162, -.076), (-.0285, .162, -.064), [(0, .0125), (0, .0155), (.2, .0165), (1, .0165)], 12, caps=False); p.mat("glass"); p.turned((-.0285, .162, -.0735), (-.0285, .162, -.071), [(0, .0100), (1, .0130)], 12)
    p.mat("glow_orange"); p.box((-.0360, .1826, -.030), (.0055, .0009, .0040), .0003); p.mat("glow_green"); p.box((-.0360, .1826, -.014), (.0055, .0009, .0040), .0003)
    if fine:
        for i in range(8): p.mat("gunmetal"); p.box((-.0285, .1822, .006 + .0048 * i), (.014, .0016, .0013), .0004)
        for z in (-.050, .050): p.mat("worn"); p.turned((-.0492, .160, z), (-.0525, .160, z), [(0, .0046), (.6, .0046), (1, .0034)], high=6)
    # Grips, trigger and a cable.
    p.mat("rubber"); p.plate(ring([(-.030, .022), (.022, .022), (.012, -.035), (.002, -.094), (-.046, -.089), (-.036, -.035)], 4 if fine else 1), -.0190, .0190, .009)
    p.mat("gunmetal"); p.pipe([(0, .015, .070), (0, -.018, .066), (0, -.034, .044), (0, -.034, .012)], .0040, 5); p.mat("red"); p.box((0, -.002, .034), (.0050, .013, .0048), .002)
    p.mat("rubber"); p.turned((0, .015, .260), (0, -.078, .250), [(0, .017)] + [q for i in range(6) for q in ((.05 + .15 * i, .0215), (.14 + .15 * i, .0215), (.155 + .15 * i, .0185), (.19 + .15 * i, .0185))] + [(1, .016)] if fine else [(0, .020), (.9, .0215), (1, .016)], 8)
    p.mat("olive"); p.box((0, .014, .255), (.024, .011, .036), .004); p.mat("rubber"); p.pipe([(-.046, .040, -.180), (-.074, .026, -.120), (-.078, .030, -.030), (-.060, .040, .030)], .0068, 6)
    for i in range(5): # One stripe for every wall that it took down.
        z = -.180 + .024 * i; n = 9 if fine else 4; v = []
        for k in range(n):
            t = math.pi * (.985 - .24 * k / (n - 1))
            for r, d in ((.0580, 0), (.0594, .0004), (.0594, .0106), (.0580, .011)): v.append(P(math.cos(t) * r, .07 + math.sin(t) * r, z - .0055 + d))
        p.mat("red" if i < 4 else "white"); p.add(v, [[4 * k + j, 4 * k + j + 1, 4 * k + j + 5, 4 * k + j + 4] for k in range(n - 1) for j in range(3)] + [[0, 1, 2, 3], [4 * n - 4, 4 * n - 3, 4 * n - 2, 4 * n - 1]])
    return p
def warhead(fine):
    p = Part(fine); t = lambda z0, z1, rr, low=14: p.turned((0, .07, z0), (0, .07, z1), rr, low)
    p.mat("red"); t(.396, .604, [(0, .040), (.05, .0440), (.42, .0465), (.50, .0495), (.62, .0480), (.74, .0405), (.86, .0280), (.95, .0140), (.965, .0110)] if fine else [(0, .042), (.42, .0465), (.50, .0495), (.62, .0480), (.74, .0405), (.86, .0280), (.965, .0110)])
    p.mat("white"); t(.470, .489, [(0, .0470), (.1, .0490), (.9, .0503), (1, .0490)]); p.mat("gold"); t(.592, .612, [(0, .0125), (.35, .0125), (.75, .0090), (1, .0020)], 8)
    if fine:
        for i in range(6): a = i * math.tau / 6; p.mat("worn"); p.turned((math.cos(a) * .044, .07 + math.sin(a) * .044, .512), (math.cos(a) * .0510, .07 + math.sin(a) * .0510, .514), [(0, .0040), (.7, .0040), (1, .0028)], high=6)
    return p

# -- The Bolt: lightning between two rails.
def bolt(fine):
    p = Part(fine)
    B = [(-.252, .018), (-.236, .070), (-.215, .100), (-.13, .113), (-.05, .116), (.06, .113), (.125, .104), (.150, .078), (.150, .040), (.128, .002), (.02, -.006), (-.12, -.006), (-.20, -.002)]
    p.mat("violet"); p.plate(ring(B, 6) if fine else B, -.0360, .0360, .010 if fine else .008)
    if fine:
        p.mat("violet2"); A = [(-.195, .086), (-.12, .100), (-.05, .103), (.06, .100), (.108, .090), (.112, .078), (.03, .074), (-.17, .070)]; p.plate(ring(A, 5), -.0385, .0385, .0030)
        for x in (-1, 1):
            for z in (-.200, .118): p.mat("worn"); p.turned((x * .035, .034, z), (x * .0392, .034, z), [(0, .0066), (.6, .0066), (1, .0050)], high=6)
            for i in range(6): p.mat("black"); p.plate([(-.172 + .014 * i, .020), (-.165 + .014 * i, .020), (-.158 + .014 * i, .056), (-.165 + .014 * i, .056)], x * .0366 - .0012, x * .0366 + .0012, .0003)
            p.mat("gold"); p.plate([(-.03, .012), (.115, .012), (.121, .017), (-.03, .017)], x * .0368 - .001, x * .0368 + .001, .0004)
    p.mat("gunmetal"); p.plate(ring([(-.24, .086), (-.24, .002), (-.29, -.020), (-.335, -.036), (-.352, .010), (-.350, .062), (-.30, .078)], 5 if fine else 1), -.0215, .0215, .010)
    p.mat("rubber"); p.plate([(-.342, .068), (-.364, .064), (-.366, .01), (-.350, -.046), (-.328, -.040)], -.0250, .0250, .006)
    # The rails.
    for up in (1, -1):
        y = .060 + up * .038; e = lambda z, a, b: (z, y + (a if up > 0 else -a)); o = [(.10, y - .0115), (.10, y + .0115), (.695, y + (.0075 if up > 0 else .0115)), (.746, y + (-.006 if up > 0 else .006)), (.695, y - (.0115 if up > 0 else .0075))]
        p.mat("worn"); p.plate(o, -.0150, .0150, .003); p.mat("gold"); p.box((0, y - up * .0122, .42), (.0075, .0018, .275), .0008)
        if fine:
            for i in range(9): p.mat("black"); p.box((-.0150, y, .165 + .062 * i), (.0010, .0052, .011), .0004); p.box((.0150, y, .165 + .062 * i), (.0010, .0052, .011), .0004); p.mat("worn"); p.box((0, y + up * .0118, .150 + .060 * i), (.0100, .0014, .004), .0006)
    p.mat("glow_cyan"); p.turned((0, .06, .12), (0, .06, .706), [(0, .0098), (.95, .0070), (1, .0020)], 6)
    def hoop(z, r, th, a, b):
        N, M = (56, 14) if fine else (a, b); v, f = [], []
        for i in range(N):
            t = i * math.tau / N
            for k in range(M): u = k * math.tau / M; q = r + math.cos(u) * th; v.append(P(math.cos(t) * q, .06 + math.sin(t) * q, z + math.sin(u) * th))
        for i in range(N):
            for k in range(M): j, l = (i + 1) % N, (k + 1) % M; f.append([i * M + k, i * M + l, j * M + l, j * M + k])
        p.add(v, f)
    for i in range(6):
        z, r = .17 + .095 * i, .058 - .0035 * i; p.mat("copper" if i % 2 else "gunmetal")
        if fine and i % 2: [hoop(z + (k - 1) * .0052, r, .0036, 0, 0) for k in range(3)]; p.mat("gunmetal"); hoop(z, r - .0022, .0062, 0, 0)
        else: hoop(z, r, .0084, 14, 5)
        p.mat("glow_blue"); hoop(z + .0128, r - .0055, .0030, 12, 4)
    # The ball where the charge gathers.
    p.mat("glow_cyan"); n, m = (40, 20) if fine else (12, 6); v, f = [], []
    for y in range(m + 1):
        for x in range(n): a, t = y * math.pi / m, x * math.tau / n; v.append(P(-math.cos(a) * .0415, .062 + math.sin(a) * math.cos(t) * .0265, -.02 + math.sin(a) * math.sin(t) * .0265))
    for y in range(m):
        for x in range(n): f.append([y * n + x, y * n + (x + 1) % n, (y + 1) * n + (x + 1) % n, (y + 1) * n + x])
    p.add(v, f)
    for x in (-1, 1): p.mat("gold"); p.turned((x * .034, .062, -.02), (x * .0415, .062, -.02), [(0, .0350), (.7, .0350), (1, .0320), (1, .0262), (.4, .0255)], 14, caps=False)
    # The scope on its rail.
    p.mat("gunmetal"); p.box((0, .122, -.03), (.0115, .010, .070), .003); S = [(0, .0135), (0, .0178), (.03, .0188), (.14, .0188), (.19, .0140), (.50, .0140), (.51, .0165), (.60, .0165), (.61, .0140), (.78, .0140), (.86, .0212), (.985, .0224), (1, .0215), (1, .0180)]
    p.turned((0, .152, -.104), (0, .152, .064), S if fine else [S[0], S[2], S[3], S[4], S[9], S[10], S[12], S[13]], 12, caps=False); p.mat("glass"); p.turned((0, .152, -.1015), (0, .152, -.098), [(0, .0100), (1, .0150)], 12); p.mat("glow_blue"); p.turned((0, .152, .056), (0, .152, .060), [(0, .0188), (1, .0150)], 12)
    if fine: p.mat("worn"); p.turned((0, .164, -.012), (0, .1745, -.012), [(0, .0078), (.85, .0078), (1, .0065)]); [p.turned((0, .152, z), (0, .152, z + .009), [(0, .0140), (.15, .0166), (.85, .0166), (1, .0140)]) for z in (-.066, .018)]
    p.mat("rubber"); p.plate(ring([(-.076, .002), (-.024, .002), (-.036, -.052), (-.048, -.112), (-.098, -.105), (-.084, -.052)], 4 if fine else 1), -.0180, .0180, .009)
    p.mat("gunmetal"); p.pipe([(0, 0, .030), (0, -.026, .024), (0, -.037, 0), (0, -.030, -.032)], .0040, 5); p.mat("glow_cyan"); p.box((0, -.012, -.008), (.0040, .012, .0040), .001)
    p.mat("gunmetal"); p.plate([(.140, .008), (.330, .008), (.310, -.020), (.165, -.020)], -.0210, .0210, .005)
    p.mat("rubber"); p.pipe([(-.030, .015, -.200), (-.060, -.010, -.120), (-.058, -.012, .040), (-.024, 0, .150)], .0060, 6); p.mat("glow_blue"); p.pipe([(-.026, .094, -.200), (-.046, .112, -.140), (-.044, .122, -.060), (-.040, .118, .040), (-.022, .104, .130)], .0036, 5)
    return p

ALL = dict(hailstorm=(hailstorm, pump, (.165, -.19, .30)), rattler=(rattler, barrels, (.19, -.25, .27)), rocket=(rocket, warhead, (.20, -.23, .36)), bolt=(bolt, None, (.17, -.215, .30)))
# -- Materials.
def engraving():
    """Leaves that curl, as an engraver draws them, with a storm of hail in the middle. White is untouched steel."""
    from PIL import Image, ImageDraw, ImageFilter
    W, H = 2048, 1024; im = Image.new("L", (W, H), 0); d = ImageDraw.Draw(im); g = Image.new("L", (W, H), 0); dg = ImageDraw.Draw(g)
    def curl(x, y, r, turn, way, depth):
        pts = []
        for i in range(90): t = i / 89; a = turn + way * t * 8.2; q = r * (1 - t) ** 1.15; pts.append((x + math.cos(a) * q, y + math.sin(a) * q))
        for w in (0, 1): d.line([(a + w * 5, b + w * 5) for a, b in pts], fill=255 if not w else 120, width=max(2, int(r * .055)), joint="curve")
        for i in range(4, 62, 5): # Small leaves on the outside.
            a = turn + way * i / 89 * 8.2; q = r * (1 - i / 89) ** 1.15; l = r * .30 * (1 - i / 89); px, py = x + math.cos(a) * q, y + math.sin(a) * q; b = a + way * .7
            d.polygon([(px, py), (px + math.cos(b) * l, py + math.sin(b) * l), (px + math.cos(b + .55 * way) * l * .55, py + math.sin(b + .55 * way) * l * .55)], fill=235)
        if depth:
            a = turn; px, py = x + math.cos(a) * r, y + math.sin(a) * r; curl(px + math.cos(a) * r * .55, py + math.sin(a) * r * .55, r * .62, a + math.pi, -way, depth - 1)
    for x, y, r, t, w in ((330, 330, 165, 2.6, 1), (330, 700, 165, 3.6, -1), (690, 270, 130, -.6, -1), (690, 760, 130, .6, 1), (1720, 330, 165, .5, -1), (1720, 700, 165, -.5, 1), (1360, 270, 130, 3.7, 1), (1360, 760, 130, 2.5, -1)): curl(x, y, r, t, w, 1)
    cx, cy = 1024, 512; dg.ellipse((cx - 236, cy - 236, cx + 236, cy + 236), outline=255, width=17); dg.ellipse((cx - 200, cy - 200, cx + 200, cy + 200), outline=255, width=6)
    for (x, y, r) in ((-70, -60, 62), (0, -92, 78), (76, -58, 60)): dg.ellipse((cx + x - r, cy + y - r, cx + x + r, cy + y + r), fill=255)
    dg.rectangle((cx - 125, cy - 60, cx + 128, cy - 6), fill=255)
    for i, (x, y) in enumerate(((-96, 46), (-40, 78), (22, 44), (80, 84), (-72, 122), (0, 138), (56, 130))): r = 15 + i % 3 * 5; dg.ellipse((cx + x - r, cy + y - r, cx + x + r, cy + y + r), fill=255)
    for y in (70, H - 70): dg.line([(70, y), (W - 70, y)], fill=255, width=12)
    for x in (70, W - 70): dg.line([(x, 70), (x, H - 70)], fill=255, width=12)
    d.ellipse((cx - 262, cy - 262, cx + 262, cy + 262), fill=0); return im.filter(ImageFilter.GaussianBlur(2)), g.filter(ImageFilter.GaussianBlur(1.5))
MADE = {}
def material(name):
    if name in MADE: return MADE[name]
    m = MADE[name] = bpy.data.materials.new(name); m.use_nodes = True; n, l = m.node_tree.nodes, m.node_tree.links; b = n["Principled BSDF"]
    new = lambda k, **a: [setattr(q := n.new("ShaderNode" + k), x, y) for x, y in a.items()][:0] or q if a else n.new("ShaderNode" + k)
    def mth(op, a, c=None, clamp=False):
        q = n.new("ShaderNodeMath"); q.operation = op; q.use_clamp = clamp
        for i, v in enumerate((a, c)):
            if v is None: continue
            if isinstance(v, (int, float)): q.inputs[i].default_value = v
            else: l.new(v, q.inputs[i])
        return q.outputs[0]
    def mixc(t, a, c):
        q = n.new("ShaderNodeMix"); q.data_type = "RGBA"
        for i, v in ((0, t), (6, a), (7, c)):
            if isinstance(v, tuple): q.inputs[i].default_value = (*v, 1)
            elif isinstance(v, (int, float)): q.inputs[i].default_value = v
            else: l.new(v, q.inputs[i])
        return q.outputs[2]
    geo = n.new("ShaderNodeNewGeometry"); pos = geo.outputs["Position"]; xyz = n.new("ShaderNodeSeparateXYZ"); l.new(pos, xyz.inputs[0])
    def noise(scale, detail=6, rough=.6, stretch=(1, 1, 1)):
        mp = n.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = stretch; l.new(pos, mp.inputs[0]); t = n.new("ShaderNodeTexNoise"); t.inputs["Scale"].default_value = scale; t.inputs["Detail"].default_value = detail; t.inputs["Roughness"].default_value = rough; l.new(mp.outputs[0], t.inputs["Vector"]); return t.outputs[0]
    def step(v, a, c): q = n.new("ShaderNodeMapRange"); q.interpolation_type = "SMOOTHSTEP"; l.new(v, q.inputs[0]); q.inputs[1].default_value = a; q.inputs[2].default_value = c; return q.outputs[0]
    # Where an edge is: the rounded normal is not the real one there.
    bv = n.new("ShaderNodeBevel"); bv.samples = 8; bv.inputs[0].default_value = .0016; dt = n.new("ShaderNodeVectorMath"); dt.operation = "DOT_PRODUCT"; l.new(bv.outputs[0], dt.inputs[0]); l.new(geo.outputs["True Normal"], dt.inputs[1])
    edge = step(mth("ADD", mth("SUBTRACT", 1, dt.outputs["Value"]), mth("MULTIPLY", mth("SUBTRACT", noise(140), .5), .10)), .015, .10)
    ao = n.new("ShaderNodeAmbientOcclusion"); ao.samples = 8; ao.inputs["Distance"].default_value = .012; dirt = mth("MULTIPLY", step(mth("SUBTRACT", 1, ao.outputs["AO"]), .25, .85), step(noise(60), .30, .65))
    scratch = step(noise(500, 3, .5, (1, .05, 1)), .60, .74)
    def bump(h, strength, dist=.0006, normal=None): q = n.new("ShaderNodeBump"); q.inputs["Strength"].default_value = strength; q.inputs["Distance"].default_value = dist; l.new(h, q.inputs["Height"]); l.new(normal or bv.outputs[0], q.inputs["Normal"]); return q.outputs[0]
    def finish(col, rough, metal, normal): 
        if isinstance(col, tuple): col = mixc(0, col, col)
        l.new(mixc(mth("MULTIPLY", dirt, .8), col, (.018, .012, .010)), b.inputs["Base Color"])
        for v, k in ((rough, "Roughness"), (metal, "Metallic")):
            if isinstance(v, (int, float)): b.inputs[k].default_value = v
            else: l.new(v, b.inputs[k])
        l.new(normal, b.inputs["Normal"]); return m
    if name.startswith("glow_"):
        b.inputs["Base Color"].default_value = (0, 0, 0, 1); b.inputs["Emission Color"].default_value = (*dict(green=(.10, 1, .22), red=(1, .045, .02), orange=(1, .30, .04), cyan=(.10, .82, 1), blue=(.05, .26, 1))[name[5:]], 1)
        lw = n.new("ShaderNodeLayerWeight"); lw.inputs[0].default_value = .35; l.new(mth("SUBTRACT", 3.4, mth("MULTIPLY", lw.outputs["Facing"], 2.4)), b.inputs["Emission Strength"]); return m
    if name in ("olive", "orange", "yellow", "red", "white", "violet", "violet2"): # Paint that has seen fights: bare steel where it hits something.
        col = dict(olive=(.105, .135, .050), orange=(.78, .190, .018), yellow=(.86, .50, .025), red=(.52, .022, .014), white=(.70, .67, .60), violet=(.085, .055, .30), violet2=(.26, .19, .66))[name]; metal = name.startswith("violet")
        chip = mth("MAXIMUM", edge, step(mth("ADD", noise(26, 9, .72), mth("MULTIPLY", edge, .2)), .66, .69) if not metal else mth("MULTIPLY", scratch, .3)); base = mixc(noise(11, 5), tuple(c * .72 for c in col), tuple(min(1, c * 1.18) for c in col))
        b.inputs["Coat Weight"].default_value = .5 if metal else .15; b.inputs["Coat Roughness"].default_value = .1
        return finish(mixc(chip, base, (.42, .41, .40)), mth("ADD", mth("MULTIPLY", noise(50), .2), .22 if metal else .36), mth("MAXIMUM", chip, .75 if metal else 0), bump(mth("SUBTRACT", noise(300, 3), mth("MULTIPLY", chip, .8)), .10))
    if name == "gunmetal": return finish(mixc(mth("MAXIMUM", edge, mth("MULTIPLY", scratch, .4)), mixc(noise(12), (.055, .058, .068), (.105, .105, .118)), (.55, .53, .50)), mth("ADD", mth("MULTIPLY", noise(45), .2), .24), 1, bump(noise(260, 3), .07))
    if name == "copper": return finish(mixc(mth("MULTIPLY", noise(60), .7), (.86, .36, .16), (.42, .16, .08)), .24, 1, bump(scratch, .1))
    if name == "glass": b.inputs["Coat Weight"].default_value = 1; return finish((.010, .035, .070), .05, 0, bv.outputs[0])
    if name == "blued": return finish(mixc(mth("MAXIMUM", edge, mth("MULTIPLY", scratch, .35)), mixc(noise(9), (.030, .040, .075), (.075, .080, .11)), (.52, .50, .48)), mth("ADD", mth("MULTIPLY", noise(45), .18), .16), 1, bump(scratch, .12))
    if name == "shield": return finish(mixc(mth("MAXIMUM", edge, mth("MULTIPLY", step(noise(38, 9, .7), .55, .66), .8)), (.028, .028, .034), (.36, .34, .33)), mth("ADD", mth("MULTIPLY", noise(45), .25), .25), 1, bump(noise(160), .15))
    if name == "worn": return finish(mixc(mth("MAXIMUM", edge, scratch), (.20, .20, .22), (.70, .68, .65)), mth("ADD", mth("MULTIPLY", noise(60), .22), .18), 1, bump(scratch, .2))
    if name == "gold": return finish(mixc(edge, (.83, .47, .12), (1, .70, .28)), .2, 1, bump(noise(90), .08))
    if name == "brass": return finish(mixc(mth("MULTIPLY", noise(70), .8), (.80, .50, .16), (.45, .24, .08)), .24, 1, bump(scratch, .1))
    if name == "black": return finish((.004, .004, .005), .8, 0, bv.outputs[0])
    if name == "rubber": return finish(mixc(edge, (.018, .018, .020), (.06, .06, .06)), .7, 0, bump(mth("SINE", mth("MULTIPLY", xyz.outputs[2], 900)), .4, .001))
    if name == "leather": return finish(mixc(mth("MAXIMUM", edge, step(noise(30), .5, .8)), (.045, .020, .010), (.13, .060, .028)), .52, 0, bump(noise(420, 4), .5, .0008))
    if name == "shell":
        b.inputs["Coat Weight"].default_value = .5; b.inputs["Coat Roughness"].default_value = .15
        ribs = mth("MULTIPLY", mth("ABSOLUTE", mth("SINE", mth("MULTIPLY", mth("ADD", xyz.outputs[0], xyz.outputs[1]), 1500))), 1)
        return finish(mixc(edge, mixc(noise(50), (.62, .020, .012), (.40, .010, .010)), (.80, .10, .06)), .38, 0, bump(ribs, .35, .0008))
    if name in ("wood", "wood2"):
        b.inputs["Coat Weight"].default_value = .7; b.inputs["Coat Roughness"].default_value = .12
        warp = noise(7, 3, .5, (1, .35, 1)); w = mth("SINE", mth("ADD", mth("MULTIPLY", mth("ADD", xyz.outputs[2], mth("MULTIPLY", xyz.outputs[0], .45)), 330), mth("MULTIPLY", warp, 46)))
        grain = mth("ADD", mth("MULTIPLY", w, .5), .5); fine = noise(900, 4, .6, (1, .025, 1))
        col = mixc(mth("MULTIPLY", grain, mth("ADD", mth("MULTIPLY", fine, .9), .25), True), (.095, .028, .008), (.36, .125, .030) if name == "wood" else (.42, .160, .042)); col = mixc(mth("MULTIPLY", edge, .5), col, (.50, .25, .09)); nrm = bump(fine, .10)
        if name == "wood": # Cut diamonds where the hand holds it.
            q = mth("MAXIMUM", mth("ABSOLUTE", mth("SINE", mth("MULTIPLY", mth("ADD", xyz.outputs[1], mth("MULTIPLY", xyz.outputs[2], 1.6)), 620))), mth("ABSOLUTE", mth("SINE", mth("MULTIPLY", mth("SUBTRACT", xyz.outputs[1], mth("MULTIPLY", xyz.outputs[2], 1.6)), 620))))
            where = mth("MULTIPLY", mth("MULTIPLY", step(xyz.outputs[1], -.192, -.188), mth("SUBTRACT", 1, step(xyz.outputs[1], -.125, -.121))), mth("SUBTRACT", 1, step(xyz.outputs[2], .034, .037))); cut = mth("MULTIPLY", step(q, .80, .97), where); nrm = bump(cut, .8, -.0012, nrm); col = mixc(mth("MULTIPLY", cut, .7), col, (.020, .006, .002))
        return finish(col, .42, 0, nrm)
    if name == "engraved":
        nm = n.new("ShaderNodeSeparateXYZ"); l.new(geo.outputs["Normal"], nm.inputs[0]); side = step(mth("ABSOLUTE", nm.outputs[0]), .90, .97); roof = step(nm.outputs[2], .80, .92)
        uv = n.new("ShaderNodeCombineXYZ"); l.new(mth("DIVIDE", mth("ADD", xyz.outputs[1], .098), .200), uv.inputs[0]); l.new(mth("DIVIDE", mth("SUBTRACT", xyz.outputs[2], .002), .100), uv.inputs[1]); got = []
        uv2 = n.new("ShaderNodeCombineXYZ"); l.new(mth("DIVIDE", mth("ADD", xyz.outputs[1], .045), .175), uv2.inputs[0]); l.new(mth("ADD", mth("DIVIDE", xyz.outputs[0], .080), .5), uv2.inputs[1])
        for i, im in enumerate(engraving()):
            a = np.asarray(im, np.float32)[::-1] / 255; g = bpy.data.images.new(f"cut{i}", a.shape[1], a.shape[0], float_buffer=True, is_data=True); g.pixels.foreach_set(np.stack([a, a, a, np.ones_like(a)], -1).ravel()); g.update()
            t = n.new("ShaderNodeTexImage"); t.image = g; t.extension = "CLIP"; l.new(uv.outputs[0], t.inputs[0])
            t2 = n.new("ShaderNodeTexImage"); t2.image = g; t2.extension = "CLIP"; l.new(uv2.outputs[0], t2.inputs[0]); got.append(mth("ADD", mth("MULTIPLY", t.outputs[0], side), mth("MULTIPLY", t2.outputs[0], roof), True))
        cut, inlay = got
        col = mixc(mth("MAXIMUM", mth("MULTIPLY", edge, .8), mth("MULTIPLY", scratch, .3)), mixc(noise(14, 4), (.34, .35, .39), (.52, .51, .52)), (.85, .83, .80)); col = mixc(mth("MULTIPLY", cut, .82), col, (.030, .026, .034)); col = mixc(inlay, col, (.95, .58, .16))
        return finish(col, mth("ADD", mth("MULTIPLY", noise(50), .16), .17), 1, bump(mth("SUBTRACT", mth("MULTIPLY", inlay, .7), cut), .7, .0009))
    raise SystemExit(name)

# -- The light of the yard: its sky, and the sun on the left, as at the start of a fight.
YAW = math.radians(45); base = os.path.dirname(os.path.abspath(__file__)); f = "sky.npy"
sky = np.load(f); k = max(1, sky.shape[1] // 1024); sky = sky[::k, ::k]; h, wd = sky.shape[:2]; full = np.zeros((wd // 2, wd, 3), np.float32)
for i in range(wd // 2): a = np.pi / 2 - (i + .5) / (wd // 2) * np.pi; full[i] = sky[int(np.clip((1.45 - a) / 1.57 * h, 0, h - 1))] if a > -.02 else np.array([.16, .075, .06]) * (.5 + .5 * math.cos(a))
full = np.roll(full, wd // 2, 1); im = bpy.data.images.new("sky", wd, wd // 2, float_buffer=True); im.pixels.foreach_set(np.concatenate([full[::-1], np.ones((*full.shape[:2], 1), np.float32)], -1).astype(np.float32).ravel()); im.update()
s.world = bpy.data.worlds.new("w"); s.world.use_nodes = True; n, l = s.world.node_tree.nodes, s.world.node_tree.links; env = n.new("ShaderNodeTexEnvironment"); env.image = im; tc = n.new("ShaderNodeTexCoord"); mp = n.new("ShaderNodeMapping"); mp.inputs["Rotation"].default_value[2] = -math.pi / 2 - YAW
l.new(tc.outputs["Generated"], mp.inputs[0]); l.new(mp.outputs[0], env.inputs[0]); l.new(env.outputs[0], n["Background"].inputs[0]); n["Background"].inputs[1].default_value = 1.5
def lamp(kind, way, power, col, size):
    la = bpy.data.lights.new("l", kind); la.energy = power; la.color = col; o = bpy.data.objects.new("l", la); s.collection.objects.link(o); w = Vector(way).normalized(); o.rotation_euler = w.to_track_quat("Z", "Y").to_euler()
    if kind == "SUN": la.angle = size
    else: la.size = size; o.location = w * 2.2 + Vector((0, .2, 0))
turn = Matrix.Rotation(YAW, 3, "Z"); sun = turn @ Vector((-.72, .56, .46)); lamp("SUN", sun, 4.6, (1, .56, .27), .06); lamp("AREA", (-.25, -.35, 1), 42, (.72, .66, 1), 1.6); lamp("AREA", (-1, .5, .25), 26, (1, .55, .30), 1.2)
# The eye of the player, seen from the weapon: the other way round of View::weapon_in_hand.
yaw, pitch, at = -.055, .035, Vector(ALL[NAME][2]); cy, sy, cp, sp = math.cos(yaw), math.sin(yaw), math.cos(pitch), math.sin(pitch)
ahead = Vector((sy * cp, sp, cy * cp)); right = Vector((cy, 0, -sy)); up = ahead.cross(right); inv = lambda v: Vector((v.dot(right), v.dot(up), v.dot(ahead)))
eye = inv(-at); cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); s.collection.objects.link(co); s.camera = co
R, U, A = (P(*inv(Vector(v))) for v in ((1, 0, 0), (0, 1, 0), (0, 0, 1))); co.matrix_world = Matrix.Translation(P(*eye)) @ Matrix((R, U, -A)).transposed().to_4x4(); cam.sensor_fit = "VERTICAL"; cam.sensor_height = 24; cam.lens = 24 * .72; cam.clip_start = .01
s.render.engine = "CYCLES"; c = s.cycles; c.device = "CPU"; c.use_denoising = True; c.max_bounces = 5; c.sample_clamp_indirect = 3; s.view_settings.view_transform = "Standard"
def paper(a): a = a * 1.12; a = a * (1 + a * .12) / (1 + a * .55); return np.clip(a, 0, 1) ** (1 / 2.2)
KINDS = [k for k in ALL[NAME][:2] if k]; high = [k(True).build(f"fine{i}") for i, k in enumerate(KINDS)]
if NAME == "rattler": high[1].location = P(0, .03, 0); bpy.context.view_layer.update()

if MODE == "look":
    c.samples = 48; s.render.resolution_x, s.render.resolution_y = 1000, 560; s.render.film_transparent = True; s.render.image_settings.file_format = "OPEN_EXR"; s.render.filepath = OUT + ".exr"
    if len(sys.argv) > 3: # From the left, to judge the engraving.
        co.location = P(-.75, .25, .10); co.rotation_euler = (P(0, .03, .12) - co.location).to_track_quat("-Z", "Y").to_euler(); cam.lens = 17
    t = time.time(); bpy.ops.render.render(write_still=True); print("render", time.time() - t); r = bpy.data.images.load(OUT + ".exr"); a = np.empty(1000 * 560 * 4, np.float32); r.pixels.foreach_get(a); a = a.reshape(560, 1000, 4)[::-1]
    from PIL import Image
    Image.fromarray((paper(a[..., :3] + np.array([.05, .03, .06]) * (1 - a[..., 3:])) * 255).astype("uint8")).save(OUT)
    sys.exit()

# -- The one with few triangles, each piece of it with its own place on the sheet.
SIZE, S = int(sys.argv[3]), int(sys.argv[4]); low = [k(False).build(f"low{i}") for i, k in enumerate(KINDS)]
if NAME == "rattler": low[1].location = P(0, .03, 0); bpy.context.view_layer.update()
glows = [[o.data.materials[q.material_index].name.startswith("glow_") for q in o.data.polygons] for o in low]
for o in bpy.data.objects: o.select_set(o in low)
bpy.context.view_layer.objects.active = low[0]; bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.uv.smart_project(angle_limit=1.05, island_margin=0, area_weight=.3); bpy.ops.uv.select_all(action="SELECT"); bpy.ops.uv.average_islands_scale(); bpy.ops.object.mode_set(mode="OBJECT")
def islands(me):
    """Faces that hang together on the sheet."""
    uv = me.uv_layers.active.data; seen = {}; up = list(range(len(me.polygons)))
    def root(i):
        while up[i] != i: up[i] = up[up[i]]; i = up[i]
        return i
    for q in me.polygons:
        ls = list(q.loop_indices)
        for a, b in zip(ls, ls[1:] + ls[:1]):
            k = tuple(sorted(((me.loops[i].vertex_index, round(uv[i].uv.x, 5), round(uv[i].uv.y, 5)) for i in (a, b))))
            if k in seen: up[root(q.index)] = root(seen[k])
            else: seen[k] = q.index
    g = {}
    for q in me.polygons: g.setdefault(root(q.index), []).append(q)
    return g.values()
E = P(*eye); far = P(-.9, .5, .2)
for o in low: # What the player has close to his eye gets most of the sheet.
    uv = o.data.uv_layers.active.data
    for g in islands(o.data):
        total = sum(q.area for q in g) or 1; near = 0
        for q in g: d = E - q.center; near += q.area * max(0, q.normal.dot(d.normalized())) ** .5 / max(.18, d.length)
        near /= total; k = max(.55, near) if near > .05 else .42; k *= .26 if sum(q.center.y * q.area for q in g) / total < eye.z + .13 else 1
        for q in g:
            for i in q.loop_indices: uv[i].uv = uv[i].uv * k
bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.uv.select_all(action="SELECT"); bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method="FRACTION", margin=2.2 / SIZE, shape_method="CONCAVE"); bpy.ops.object.mode_set(mode="OBJECT")
sheet = bpy.data.images.new("sheet", SIZE, SIZE, float_buffer=True, alpha=True); sheet.pixels.foreach_set(np.zeros(SIZE * SIZE * 4, np.float32)); sheet.update(); t = bpy.data.materials.new("bake"); t.use_nodes = True; q = t.node_tree.nodes.new("ShaderNodeTexImage"); q.image = sheet; t.node_tree.nodes.active = q
for o in low:
    o.data.materials.clear(); o.data.materials.append(t); o.hide_render = False
    for v in ("visible_camera", "visible_diffuse", "visible_glossy", "visible_transmission", "visible_shadow"): setattr(o, v, False)
c.samples = S; bk = s.render.bake; bk.use_selected_to_active = True; bk.cage_extrusion = .0055; bk.max_ray_distance = .014; bk.margin = 0; bk.use_clear = False; bk.view_from = "ACTIVE_CAMERA"
clock = time.time()
for hi, lo in zip(high, low):
    for o in bpy.data.objects: o.select_set(o in (hi, lo))
    bpy.context.view_layer.objects.active = lo; bpy.ops.object.bake(type="COMBINED")
print("bake", time.time() - clock); a = np.empty(SIZE * SIZE * 4, np.float32); sheet.pixels.foreach_get(a); np.save(OUT + ".npy", a.reshape(SIZE, SIZE, 4)[::-1])
out = {}
for o, name, glow in zip(low, ("body", "part"), glows):
    me = o.data; uv = me.uv_layers.active.data; seen, corners, faces = {}, [], []; nor = me.corner_normals
    for q in me.polygons:
        f = []
        for i in q.loop_indices:
            p = me.vertices[me.loops[i].vertex_index].co; m = nor[i].vector; k = tuple(round(v, 5) for v in (p.x, p.z, p.y, m.x, m.z, m.y, uv[i].uv.x, 1 - uv[i].uv.y)) + (int(glow[q.index]),)
            if k not in seen: seen[k] = len(corners); corners.append(k)
            f.append(seen[k])
        faces.append(f)
    out[name] = dict(corners=corners, faces=faces); print(name, len(faces), "triangles", len(corners), "corners")
json.dump(out, open(OUT + ".json", "w"))
