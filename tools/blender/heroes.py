"""Wrecker and Hangman. Each part is a soft shape of many smaller ones that flow together (a distance field), once fine and
   once with few triangles; the light on the fine one is painted on the other. Parts and their places are those of shapes.cpp.
   heroes.py look <wrecker|hangman> <out.png>             all parts put together, from the front and from behind
   heroes.py bake <wrecker|hangman> <out> <size> <samples>  out.npy and out.json
   In metres: x right, y up, z ahead."""
import sys, math, json, time
import bpy, bmesh, numpy as np
from mathutils import Vector, Matrix
from scipy import ndimage as nd
from skimage.measure import marching_cubes
MODE, WHO, OUT = sys.argv[1:4]; HANG = WHO == "hangman"; FAST = MODE == "look" and len(sys.argv) > 4
bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; P = lambda v: (v[0], v[2], v[1]); A = np.array

# -- Shapes as distances: below zero is inside.
class Clay:
    def __init__(self, lo, hi, cell):
        self.lo, self.cell = A(lo, float), cell; n = np.ceil((A(hi) - self.lo) / cell).astype(int) + 1; ax = [(self.lo[i] + np.arange(n[i]) * cell).astype(np.float32) for i in range(3)]
        self.x, self.y, self.z = np.meshgrid(*ax, indexing="ij", sparse=True); self.n = tuple(n); self.d = np.full(self.n, 9, np.float32); self.m = np.zeros(self.n, np.uint8); self.names = []; self.seed = 1
    def ball(self, c, r): q = [(a - b) / k for a, b, k in zip((self.x, self.y, self.z), c, r)]; k0 = np.sqrt(q[0] ** 2 + q[1] ** 2 + q[2] ** 2); return (k0 - 1) * min(r) * (.4 + .6 * np.minimum(k0, 1.2) / 1.2) if max(r) > 1.6 * min(r) else (k0 - 1) * (sum(r) / 3)
    def bone(self, a, b, r0, r1=None): # From a to b, thick r0 there and r1 here.
        r1 = r0 if r1 is None else r1; a, b = A(a, float), A(b, float); w = b - a; L = w @ w; p = [self.x - a[0], self.y - a[1], self.z - a[2]]; t = np.clip((p[0] * w[0] + p[1] * w[1] + p[2] * w[2]) / max(L, 1e-9), 0, 1)
        return np.sqrt((p[0] - t * w[0]) ** 2 + (p[1] - t * w[1]) ** 2 + (p[2] - t * w[2]) ** 2) - (r0 + (r1 - r0) * t)
    def box(self, c, h, r=.006, turn=None):
        p = [self.x - c[0], self.y - c[1], self.z - c[2]]
        if turn: # Around x, y, z, in degrees.
            R = np.array(Matrix.Rotation(math.radians(turn[2]), 3, "Z") @ Matrix.Rotation(math.radians(turn[1]), 3, "Y") @ Matrix.Rotation(math.radians(turn[0]), 3, "X")); p = [p[0] * R[0, i] + p[1] * R[1, i] + p[2] * R[2, i] for i in range(3)]
        q = [np.abs(a) - (k - r) for a, k in zip(p, h)]; return np.sqrt(sum(np.maximum(a, 0) ** 2 for a in q)) + np.minimum(np.maximum(np.maximum(q[0], q[1]), q[2]), 0) - r
    def drum(self, a, b, r, flat=1., round=.004): # A cylinder from a to b; flat squeezes it along z.
        a, b = A(a, float), A(b, float); w = b - a; L = np.linalg.norm(w); w = w / L; p = [self.x - a[0], self.y - a[1], (self.z - a[2])]; t = p[0] * w[0] + p[1] * w[1] + p[2] * w[2]; q = np.sqrt((p[0] - t * w[0]) ** 2 + (p[1] - t * w[1]) ** 2 + ((p[2] - t * w[2]) / flat) ** 2) - r; e = np.abs(t - L / 2) - L / 2
        q, e = q + round, e + round; return np.sqrt(np.maximum(q, 0) ** 2 + np.maximum(e, 0) ** 2) + np.minimum(np.maximum(q, e), 0) - round
    def ring(self, c, axis, r, thick): p = [self.x - c[0], self.y - c[1], self.z - c[2]]; t = sum(a * b for a, b in zip(p, axis)); q = np.sqrt(np.maximum(sum(a * a for a in p) - t * t, 0)) - r; return np.sqrt(q * q + t * t) - thick
    def noise(self, size, stretch=(1, 1, 1)):
        rng = np.random.default_rng(self.seed); self.seed += 1; g = [max(4, int(self.n[i] * self.cell / (size * stretch[i])) + 3) for i in range(3)]; a = rng.standard_normal(g).astype(np.float32); o = nd.zoom(a, [self.n[i] / (g[i] - 0) for i in range(3)], order=2, mode="nearest", grid_mode=False)
        return o[:self.n[0], :self.n[1], :self.n[2]] if o.shape != self.n else o
    def add(self, d, name, k=0.): # k: how far it flows into what is there.
        d = np.broadcast_to(d, self.n); i = self.names.index(name) if name in self.names else (self.names.append(name) or len(self.names) - 1); near = d < self.d; self.m = np.where(near, np.uint8(i), self.m)
        if k: h = np.clip(.5 + .5 * (self.d - d) / k, 0, 1); self.d = self.d * (1 - h) + d * h - k * h * (1 - h)
        else: self.d = np.minimum(self.d, d)
        self.d = self.d.astype(np.float32)
    def cut(self, d, k=0.):
        if k: h = np.clip(.5 - .5 * (self.d + d) / k, 0, 1); self.d = (self.d * (1 - h) - d * h + k * h * (1 - h)).astype(np.float32)
        else: self.d = np.maximum(self.d, -d).astype(np.float32)
    def tint(self, where, name): i = self.names.index(name) if name in self.names else (self.names.append(name) or len(self.names) - 1); self.m = np.where(np.broadcast_to(where, self.n), np.uint8(i), self.m)
    def mesh(self, name, faces):
        d = self.d.copy(); d[[0, -1]] = 1; d[:, [0, -1]] = 1; d[:, :, [0, -1]] = 1; v, f, *_ = marching_cubes(d, 0); mid = v[f].mean(1); i = np.clip(np.round(mid).astype(int), 0, A(self.n) - 1); mat = self.m[i[:, 0], i[:, 1], i[:, 2]]; v = v * self.cell + self.lo; out = []
        for low in (False, True):
            me = bpy.data.meshes.new(name); me.from_pydata([P(p) for p in v], [], f.tolist()); me.polygons.foreach_set("material_index", mat.astype(np.int32)); o = bpy.data.objects.new(name + ("_low" if low else ""), me); s.collection.objects.link(o)
            for k in self.names: me.materials.append(material(k))
            if low:
                bpy.context.view_layer.objects.active = o; q = o.modifiers.new("d", "DECIMATE"); q.ratio = min(1, faces / len(f)); q.use_collapse_triangulate = True; bpy.ops.object.modifier_apply(modifier="d")
            else:
                q = o.modifiers.new("s", "SMOOTH"); q.iterations = 2; q.factor = .5; bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="s")
            bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free(); me.shade_smooth()
            if low: me.set_sharp_from_angle(angle=1.1)
            out.append(o)
        return out

# -- Materials.
MADE = {}; lin = lambda h: tuple(((h >> k & 255) / 255) ** 2.2 for k in (16, 8, 0))
CLOTH = dict(shirt=0x8c1a12, sleeve=0x22252c, jeans=0x2b3038, black=0x17161a, cargo=0x1f1d21, strap=0x35343a, pouch=0x566a34, tape=0xc8b48c); RUBBER = dict(rubber=0x1c1a1f, glove=0x201e23, sole=0x121114, grip=0x2c2a30)
PAINTED = dict(plate=0x24242a, steelplate=0x71798a, red=0xc42216, orange=0xe8740e, yellow=0xe6a818, white=0xdcd6cc, tnt=0xb8241a, olive=0x4e6032); METAL = dict(steel=0x9a9ea8, gold=0xe8b040, dark=0x3c3d46); SKIN = dict(brown=0x8a5434, pink=0xdca486)
def material(name):
    if name in MADE: return MADE[name]
    m = MADE[name] = bpy.data.materials.new(name); m.use_nodes = True; n, l = m.node_tree.nodes, m.node_tree.links; b = n["Principled BSDF"]
    def link(v, k):
        if isinstance(v, tuple): k.default_value = (*v, 1)
        elif isinstance(v, (int, float)): k.default_value = v
        else: l.new(v, k)
    def mth(op, a, c=None): q = n.new("ShaderNodeMath"); q.operation = op; link(a, q.inputs[0]); c is not None and link(c, q.inputs[1]); return q.outputs[0]
    def mixc(t, a, c): q = n.new("ShaderNodeMix"); q.data_type = "RGBA"; link(t, q.inputs[0]); link(a, q.inputs[6]); link(c, q.inputs[7]); return q.outputs[2]
    def step(v, a, c): q = n.new("ShaderNodeMapRange"); q.interpolation_type = "SMOOTHSTEP"; link(v, q.inputs[0]); q.inputs[1].default_value = a; q.inputs[2].default_value = c; return q.outputs[0]
    tc = n.new("ShaderNodeTexCoord"); pos = tc.outputs["Object"]
    def noise(scale, detail=5, rough=.6, stretch=(1, 1, 1)): mp = n.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = stretch; l.new(pos, mp.inputs[0]); t = n.new("ShaderNodeTexNoise"); t.inputs["Scale"].default_value = scale; t.inputs["Detail"].default_value = detail; t.inputs["Roughness"].default_value = rough; l.new(mp.outputs[0], t.inputs["Vector"]); return t.outputs[0]
    def bump(h, strength, dist): q = n.new("ShaderNodeBump"); q.inputs["Strength"].default_value = strength; q.inputs["Distance"].default_value = dist; l.new(h, q.inputs["Height"]); return q.outputs[0]
    ao = n.new("ShaderNodeAmbientOcclusion"); ao.samples = 6; ao.inputs["Distance"].default_value = .025; deep = step(mth("SUBTRACT", 1, ao.outputs["AO"]), .25, .85); geo = n.new("ShaderNodeNewGeometry"); edge = step(mth("ADD", geo.outputs["Pointiness"], mth("MULTIPLY", mth("SUBTRACT", noise(60), .5), .05)), .525, .58)
    def finish(col, rough, metal=0, normal=None, dirt=.7): link(mixc(mth("MULTIPLY", deep, dirt), col, (.012, .009, .009)), b.inputs["Base Color"]); link(rough, b.inputs["Roughness"]); link(metal, b.inputs["Metallic"]); normal and l.new(normal, b.inputs["Normal"]); return m
    if name in CLOTH: c = lin(CLOTH[name]); w = n.new("ShaderNodeTexWave"); w.inputs["Scale"].default_value = 90; w.inputs["Distortion"].default_value = 1.5; l.new(pos, w.inputs[0]); return finish(mixc(mth("MULTIPLY", edge, .5), mixc(noise(16, 6, .7), tuple(v * .6 for v in c), tuple(v * 1.35 for v in c)), tuple(min(1, v * 2.2 + .02) for v in c)), .85, 0, bump(mth("ADD", w.outputs[1], noise(120, 3)), .25, .0012))
    if name in RUBBER: c = lin(RUBBER[name]); return finish(mixc(mth("MULTIPLY", edge, .7), mixc(noise(30), tuple(v * .7 for v in c), tuple(v * 1.5 for v in c)), tuple(v * 3 + .02 for v in c)), .5, 0, bump(noise(160, 3), .3, .001))
    if name in PAINTED: c = lin(PAINTED[name]); chip = mth("MAXIMUM", mth("MULTIPLY", edge, step(noise(40), .35, .5)), step(noise(30, 9, .72), .66, .69)); return finish(mixc(chip, mixc(noise(12), tuple(v * .75 for v in c), tuple(min(1, v * 1.2) for v in c)), (.40, .39, .38)), .38, mth("MULTIPLY", chip, .9), bump(mth("SUBTRACT", noise(200, 3), chip), .15, .001))
    if name in METAL: c = lin(METAL[name]); return finish(mixc(edge, mixc(noise(20), tuple(v * .7 for v in c), c), tuple(min(1, v * 1.7 + .05) for v in c)), mth("ADD", .25, mth("MULTIPLY", noise(40), .25)), .9, bump(noise(220, 3), .1, .001))
    if name in SKIN or name in ("lip", "stubble", "scar", "tattoo"):
        base = lin(SKIN["pink" if HANG else "brown"]); red = (base[0] * 1.05, base[1] * .72, base[2] * .62); c = mixc(step(noise(18, 4), .40, .66), base, red); c = mixc(mth("MULTIPLY", noise(90, 4), .25), c, tuple(v * .55 for v in base))
        if name == "lip": c = mixc(.6, c, (base[0] * .8, base[1] * .42, base[2] * .40))
        if name == "scar": c = mixc(.55, c, (min(1, base[0] * 1.5), base[1] * 1.3, base[2] * 1.3))
        if name == "stubble": c = mixc(mth("ADD", .55, mth("MULTIPLY", noise(400, 2), .5)), c, (.020, .015, .014))
        if name == "tattoo": c = mixc(.80, c, (.018, .024, .036))
        b.inputs["Subsurface Weight"].default_value = .12; b.inputs["Subsurface Radius"].default_value = (.012, .004, .002); b.inputs["Subsurface Scale"].default_value = 1.
        return finish(c, .46, 0, bump(mth("ADD", noise(260, 4, .7), mth("MULTIPLY", noise(60, 3), .6)), .35, .0010), .55)
    if name in ("blond", "redhair", "blackhair"): c = dict(blond=lin(0xe0b040), redhair=lin(0xd42414), blackhair=lin(0x1a1416))[name]; a = noise(120, 3, .6, (1, 1, .12)); return finish(mixc(step(a, .35, .7), tuple(v * .35 for v in c), tuple(min(1, v * 1.25) for v in c)), .42, 0, bump(a, .7, .002), .85)
    if name == "eye": return finish((.80, .76, .72), .12, 0, None, .4)
    if name == "iris": return finish((.05, .20, .55), .1, 0, None, .1)
    if name == "pupil": return finish((.004, .004, .005), .05, 0, None, .1)
    if name == "teeth": return finish((.80, .74, .62), .25, 0, None, .6)
    if name == "lens": lw = n.new("ShaderNodeLayerWeight"); lw.inputs[0].default_value = .4; b.inputs["Coat Weight"].default_value = 1; b.inputs["Emission Strength"].default_value = .35; l.new(mixc(step(noise(9, 2), .4, .6), (.02, .10, .22), (.12, .55, .75)), b.inputs["Emission Color"]); return finish((.01, .03, .05), .05)
    glow = dict(glow_blue=(.06, .32, 1), glow_orange=(1, .30, .03), glow_red=(1, .04, .02))[name]; b.inputs["Base Color"].default_value = (0, 0, 0, 1); b.inputs["Emission Color"].default_value = (*glow, 1); b.inputs["Emission Strength"].default_value = 2.6; return m

# -- The parts.
q = 2 if FAST else 1; skin = "pink" if HANG else "brown"; both = (-1, 1)
def folds(c, size, much, stretch=(1, 1, 1)): return np.clip(np.abs(c.noise(size, stretch)) - .8, -.8, .9) * much
def head():
    c = Clay((-.135, -.17, -.16), (.135, .29 if not HANG else .25, .165), .00165 * q); B, L = c.ball, c.bone
    c.add(B((0, .045, -.012), (.084, .094, .101)), skin); c.add(B((0, -.035, .018), (.067, .066, .076)), skin, .03); c.add(B((0, -.090, .056), (.029, .020, .022)), skin, .026)
    c.add(L((-.05, -.060, .0), (-.022, -.088, .050), .018), skin, .02); c.add(L((.05, -.060, .0), (.022, -.088, .050), .018), skin, .02); c.add(c.drum((0, -.165, -.022), (0, -.03, -.02), .056), skin, .03)
    for x in both: c.add(B((x * .050, -.006, .064), (.022, .017, .020)), skin, .022); c.add(L((x * .012, .040, .094), (x * .048, .043, .076), .0095), skin, .014)
    for x in both: c.cut(B((x * .034, .016, .106), (.021, .013, .018)), .012)
    c.add(L((0, .030, .092), (0, -.010, .115), .0085, .0125), skin, .012)
    for x in both: c.add(B((x * .012, -.015, .106), (.009, .008, .010)), skin, .008); c.cut(B((x * .0065, -.024, .111), (.0036, .004, .006)), .003)
    c.add(B((0, -.043, .080), (.034, .024, .024)), skin, .016)
    if not HANG: # A grin, a row of white teeth.
        c.cut(B((.004, -.049, .108), (.026, .0085, .014)), .003); c.add(B((.004, -.049, .086), (.024, .008, .0125)), "teeth"); c.add(L((-.024, -.041, .098), (.030, -.037, .096), .0042), "lip", .005); c.add(L((-.022, -.0585, .097), (.028, -.056, .096), .0050), "lip", .005)
    else: c.add(L((-.020, -.046, .1005), (.020, -.046, .1005), .0042), "lip", .004); c.add(L((-.017, -.0535, .1), (.017, -.0535, .1), .0050), "lip", .004); c.cut(L((-.020, -.0495, .107), (.020, -.0495, .107), .0016))
    for x in both: # Ears.
        c.add(c.box((x * .086, .008, -.010), (.007, .031, .020), .007, (0, x * 22, 0)), skin, .008); c.cut(B((x * .096, .010, -.004), (.006, .020, .011)), .004)
    if HANG:
        for x in both:
            e = A((x * .034, .0165, .0835)); c.add(B(e, (.0170,) * 3), "eye"); lid = np.maximum(B(e, (.0190,) * 3), -(c.y - (e[1] + .0055) + (c.z - e[2]) * .10)); c.add(lid, skin, .003); lid = np.maximum(B(e, (.0186,) * 3), (c.y - (e[1] - .0065))); c.add(lid, skin, .003)
            r2 = (c.x - e[0] + x * .001) ** 2 + (c.y - e[1]) ** 2; front = (c.z > e[2] + .008) & (np.abs(c.x - e[0]) < .012); eye = np.broadcast_to(c.m == c.names.index("eye"), c.n); c.tint(eye & front & (r2 < .0078 ** 2), "iris"); c.tint(eye & front & (r2 < .0036 ** 2), "pupil")
        hair = c.noise(.006, (1, 1, 5)) * .0010; c.add(np.maximum(B((0, .060, -.020), (.0935, .098, .1035)), -(c.y - .052 + (c.z - .02) * -.75)) + hair, "blond", .004)
        for x in both:
            c.add(L((x * .012, .046, .1025), (x * .052, .050, .080), .0060, .0040) + hair, "blond"); c.add(B((x * .080, -.004, .008), (.010, .040, .020)) + hair, "blond", .008)
            c.add(L((x * .004, -.034, .115), (x * .036, -.043, .101), .0115, .0100) + hair, "blond", .003); c.add(L((x * .036, -.043, .101), (x * .064, -.072, .078), .0100, .0040) + hair, "blond", .003)
        beard = np.minimum(np.minimum(B((0, -.098, .052), (.046, .038, .044)), L((-.062, -.050, .02), (-.03, -.098, .05), .020, .024)), L((.062, -.050, .02), (.03, -.098, .05), .020, .024)); c.add(np.maximum(beard, -L((-.018, -.052, .11), (.018, -.052, .11), .008)) + c.noise(.006, (1, 4, 1)) * .0015, "blond", .005)
        c.add(L((0, -.115, .068), (0, -.150, .080), .024, .006) + hair, "blond", .012)
        rng = np.random.default_rng(3)
        for i in range(11): # Combed up and forward.
            for j in range(4): x = -.075 + .015 * i; z = .066 - .040 * j; y = .060 + .092 * math.sqrt(max(.05, 1 - (x / .096) ** 2 - ((z + .02) / .108) ** 2)); c.add(L((x, y - .012, z), (x * 1.22 + rng.uniform(-.012, .012), y + (.052 - .009 * j) * rng.uniform(.75, 1.2), z + .034 - .012 * j), .0140, .0016) + hair, "blond", .004)
    else:
        cap = np.broadcast_to(B((0, .060, -.018), (.0885, .0925, .1005)), c.n); c.add(np.maximum(cap, -(c.y - .058 + (c.z - .02) * -.7)), "stubble", .003)
        spike = c.noise(.006, (1, 5, 1)) * .0014
        for i in range(8): # The red comb.
            t = i / 7; a = -.88 + t * 2.35; w = A((0, math.cos(a), -math.sin(a))); f = A((0, .060 + math.cos(a) * .082, -.018 - math.sin(a) * .092)); L1 = .112 - .055 * abs(t - .38); c.add(L(f - w * .02, f + w * L1 + A((0, 0, -.012)), .0255, .0018) + spike, "redhair", .006)
            for x in both: c.add(L(f + A((x * .018, -.008, 0)), f + w * L1 * .62 + A((x * .034, 0, 0)), .0150, .0016) + spike, "redhair", .005)
        for x in both: # Sunglasses all around, with a thick frame.
            c.add(c.box((x * .036, .017, .1035), (.036, .0200, .0070), .0065, (0, x * 13, 0)), "rubber", .003); c.add(c.box((x * .0365, .0165, .1085), (.0300, .0145, .0055), .0052, (0, x * 13, 0)), "lens"); c.add(c.box((x * .083, .022, .045), (.0048, .0085, .058), .004, (0, x * 9, 0)), "rubber")
        goat = c.noise(.006, (1, 4, 1)) * .0016; c.add(B((0, -.094, .070), (.0175, .021, .0150)) + goat, "blackhair", .005); c.add(L((0, -.10, .074), (0, -.128, .082), .0135, .004) + goat, "blackhair", .006); c.add(L((-.026, -.034, .099), (0, -.0305, .1085), .0036, .0042) + goat, "blackhair", .002); c.add(L((.026, -.032, .099), (0, -.0305, .1085), .0036, .0042) + goat, "blackhair", .002)
        c.add(c.ring((-.0945, -.030, -.004), (.2, 0, .98), .0095, .0028), "gold"); c.add(L((.044, .052, .080), (.064, -.022, .070), .0022), "scar", .004); c.tint((np.abs(c.x - (.054)) < .003) & (c.y > -.03) & (c.y < 0) & (c.z > .04), "scar")
    return c.mesh("head", 1000)

def chest():
    c = Clay((-.37, -.03, -.31), (.37, .66, .27), .0031 * q); B, L, K = c.ball, c.bone, c.box; coat = "sleeve" if HANG else "shirt"; f = folds(c, .05, .0035, (1.3, .6, 1))
    c.add(B((0, .10, 0), (.165, .16, .122)), coat); c.add(B((0, .30, -.005), (.205, .19, .140)), coat, .05)
    for x in both: c.add(B((x * .085, .345, .065), (.100, .078, .072)), coat, .03); c.add(L((x * .05, .47, -.02), (x * .20, .43, -.005), .052, .060), coat, .04); c.add(B((x * .235, .395, 0), (.088, .092, .088)), coat, .03)
    c.d += f; c.add(L((0, .40, -.02), (0, .66, .0), .064, .058), skin, .03); c.add(c.ring((0, .485, -.012), (0, .98, .15), .074, .016), coat, .006)
    # The vest: a plate in front and one behind, straps, and what hangs on it.
    vest = "steelplate" if HANG else "plate"; soft = "strap" if HANG else "black"; shell = np.maximum(np.minimum(B((0, .25, -.002), (.226, .27, .166)), 9), np.maximum(np.maximum(c.y - .425, .055 - c.y), np.abs(c.x) - .195)) ; c.add(shell + .001 * c.noise(.03), soft, .004)
    front = np.maximum(np.maximum(B((0, .275, .010), (.225, .25, .183)), -B((0, .275, -.012), (.225, .25, .183))), np.maximum(np.maximum(np.abs(c.x) - .148, np.abs(c.y - .285) - .125), np.maximum(np.abs(c.x) + (c.y - .285) - .195, .06 - c.z))); c.add(front - .004, vest)
    c.add(np.maximum(np.maximum(B((0, .275, .018), (.225, .25, .183)), -B((0, .275, -.004), (.225, .25, .183))), np.maximum(np.maximum(np.abs(c.x) - .118, np.abs(c.y - .275) - .090), .06 - c.z)) - .003, vest)
    for x in both:
        c.add(K((x * .125, .432, .0), (.030, .0125, .135), .010), "strap", .004); c.add(K((x * .125, .400, .135), (.024, .036, .010), .006, (22, 0, 0)), "strap"); c.add(K((x * .125, .396, .1515), (.018, .010, .006), .003, (22, 0, 0)), "steel")
        c.add(B((x * .250, .432, 0), (.098, .066, .100)) + .0006 * c.noise(.02), vest, .0); c.cut(np.maximum(B((x * .250, .432, 0), (.1035, .071, .1055)), np.abs(c.y - .428) - .0035)); c.add(B((x * .256, .390, 0), (.092, .060, .094)), vest); c.add(c.drum((x * .262, .478, .052), (x * .266, .505, .060), .010), "steel")
        for i in range(2): u = x * (.052 + .068 * i); c.add(K((u, .130, .170 - .020 * i), (.0290, .046, .021), .010, (0, x * 16 * i + x * 4, 0)), "pouch"); c.add(K((u, .164, .178 - .020 * i), (.0310, .018, .0215), .008, (0, x * 16 * i + x * 4, 0)), "pouch"); c.add(B((u, .153, .201 - .021 * i), (.005,) * 3), "steel")
        c.add(K((x * .205, .20, 0), (.012, .05, .10), .008), "strap")
    plane = .1975 + .018 * 0; Q = lambda y: .186 - (abs(y - .275) / .25) ** 2 * .09
    if HANG: # An H of orange paint.
        for x in both: c.tint((np.abs(c.x - x * .036) < .0105) & (np.abs(c.y - .285) < .050) & (c.z > .12), "orange")
        c.tint((np.abs(c.x) < .036) & (np.abs(c.y - .285) < .0105) & (c.z > .12), "orange")
    else: # A star of red paint.
        a = np.arctan2(c.x, c.y - .285); r0 = np.sqrt(c.x ** 2 + (c.y - .285) ** 2); w = np.abs((a / (math.tau / 5) + .5) % 1 - .5) * 2; c.tint((r0 < .060 * (1 - .62 * w) + .002) & (c.z > .12), "red")
    # The pack, its lamps and an antenna.
    c.add(K((0, .265, -.205), (.125, .155, .062), .028), "strap"); c.add(K((0, .335, -.255), (.105, .070, .022), .014), "plate" if not HANG else "steelplate"); c.add(K((0, .185, -.255), (.092, .058, .026), .018), "black")
    for y, h in ((.362, .0095), (.335, .0055)): c.add(K((0, y, -.2785), (.062, h, .005), .003), "glow_orange" if HANG else "glow_blue")
    for x in both: c.add(L((x * .145, .15, -.19), (x * .145, .37, -.19), .021), "olive" if x < 0 else "steel"); c.add(c.ring((x * .145, .20, -.19), (0, 1, 0), .021, .005), "strap"); c.add(c.ring((x * .145, .32, -.19), (0, 1, 0), .021, .005), "strap")
    c.add(L((.095, .40, -.21), (.100, .64, -.235), .0052, .0040), "dark"); c.add(L((-.10, .425, -.16), (-.045, .40, -.13), .008), "red"); c.add(K((-.150, .455, .075), (.018, .030, .013), .006, (15, 0, 0)), "dark"); c.add(B((-.150, .470, .092), (.005,) * 3), "glow_red")
    return c.mesh("chest", 1150)

def hips():
    c = Clay((-.27, -.19, -.23), (.27, .20, .24), .0028 * q); B, L, K = c.ball, c.bone, c.box; cloth = "cargo" if HANG else "jeans"
    c.add(B((0, .035, -.004), (.172, .125, .124)), cloth); c.add(B((0, -.04, -.004), (.10, .11, .10)), cloth, .05)
    for x in both: c.add(L((x * .092, .01, 0), (x * .108, -.07, 0), .092, .088), cloth, .04)
    c.d += folds(c, .045, .0032); c.add(c.drum((0, .082, 0), (0, .130, 0), .181, .77, .008), "strap", .003); c.add(c.drum((0, .10, 0), (0, .20, 0), .160, .74, .01), "sleeve" if HANG else "shirt", .006)
    c.add(K((0, .106, .143), (.040, .031, .009), .008), "gold"); c.add(K((0, .106, .149), (.028, .019, .008), .006), "dark"); c.add(K((0, .106, .153), (.007, .019, .007), .003), "gold")
    for x in both:
        for i in range(3): t = .95 + .62 * i; c.add(K((x * math.sin(t) * .183, .106, math.cos(t) * .143), (.011, .031, .011), .005, (0, x * math.degrees(t), 0)), "dark")
        c.add(K((x * .160, .038, .072), (.032, .055, .040), .012, (0, x * 38, 0)), "pouch" if x > 0 else "strap"); c.add(K((x * .165, .078, .077), (.034, .018, .042), .010, (0, x * 38, 0)), "pouch" if x > 0 else "strap"); c.add(B((x * .191, .062, .108), (.0055,) * 3), "steel")
    for i in range(3): z = -.030 - .034 * i; c.add(L((-.186 + .008 * i, -.015, z), (-.186 + .008 * i, .105, z), .0165), "tnt"); c.add(L((-.186 + .008 * i, .115, z), (-.182 + .01 * i, .150, z + .012), .0030), "tape")
    c.add(K((-.182, .045, -.062), (.024, .011, .055), .009), "black"); c.add(K((.183, -.01, -.045), (.020, .095, .042), .010, (0, 0, 4)), "black"); c.add(K((.186, .085, -.040), (.012, .035, .018), .007, (-18, 0, 4)), "grip"); c.add(K((0, .055, -.135), (.075, .050, .030), .016), "strap")
    return c.mesh("hips", 420)

def limb(name, L0, faces, make, wide=.12, more=(0, 0)):
    c = Clay((-wide, -wide, -.03 - more[0]), (wide, wide, L0 + .03 + more[1]), .0021 * q); make(c, c.ball, c.bone, c.box); hi, lo = c.mesh(name, faces); return hi, lo
def upper_arm(c, B, L, K):
    coat = "sleeve" if HANG else "shirt"; c.add(L((0, 0, 0), (0, 0, .30), .050, .043), skin); c.add(B((0, .016, .15), (.049, .047, .095)), skin, .03); c.add(B((0, -.020, .13), (.044, .040, .10)), skin, .03); c.add(B((0, .01, .035), (.064, .066, .075)), skin, .03)
    if HANG: c.add(np.maximum(c.d - .0115, c.z - .33) + folds(c, .035, .0045, (1, 1, .5)), coat); c.add(np.maximum(np.maximum(np.sqrt(c.x ** 2 + c.y ** 2) - .066, np.abs(c.z - .165) - .017), -(np.sqrt(c.x ** 2 + c.y ** 2) - .03)), "strap", .003); c.add(K((.0, .066, .165), (.02, .006, .019), .004), "orange")
    else: # A short sleeve, torn off, and a band of ink below it.
        torn = c.noise(.018) * .007; c.add(np.maximum(c.d - .0110, c.z - .135 + torn) + folds(c, .035, .0040, (1, 1, .5)), coat); near = np.abs(np.broadcast_to(c.z, c.n) - .205 - .010 * np.sin(np.arctan2(c.x, c.y) * 7)); c.tint((near < .010) & (c.d > -.01), "tattoo"); c.tint((np.abs(c.z - .232) < .0035), "tattoo")
def lower_arm(c, B, L, K):
    c.add(L((0, 0, 0), (0, 0, .30), .043, .027), skin); c.add(B((.010, .004, .085), (.044, .046, .085)), skin, .03); c.add(B((-.014, -.006, .095), (.038, .040, .085)), skin, .03); c.add(L((-.012, .034, .10), (-.006, .026, .27), .010, .006), skin, .016)
    R = np.sqrt(c.x ** 2 + c.y ** 2)
    if HANG:
        for z in (.115, .215): c.add(np.maximum(np.maximum(R - .060 + .06 * (z - .1), .035 - R), np.abs(c.z - z) - .0095), "strap", .002); c.add(K((-.0, .0625 - .05 * (z - .1), z), (.013, .0045, .0115), .003), "steel")
        c.add(K((0, .064, .165), (.007, .004, .030), .003), "orange")
    else:
        for i in range(3): c.add(L((-.026 + .02 * i, .034 - .004 * i, .09), (-.014 + .012 * i, .025, .25), .0030, .0024), skin, .006) # Veins.
        a = np.arctan2(c.x, c.y); z = np.broadcast_to(c.z, c.n); on = np.abs(a) < 1.9; wave = .118 + .016 * np.abs(((a * 3.2) % 1) - .5) * 2; c.tint(on & (np.abs(z - wave) < .0042), "tattoo"); c.tint(on & (np.abs(z - wave - .016) < .0042), "tattoo"); c.tint(on & (np.abs(z - wave - .029) < .0022), "tattoo"); c.tint((np.abs(a) < .55) & (np.abs(z - .083) < .016 * (1 - np.abs(a) / .55)), "tattoo")
        band = np.maximum(np.maximum(R - .0430, .026 - R), np.abs(c.z - .230) - .025); c.add(band - .0025 + .0007 * np.sin(c.z * 900), "yellow"); c.add(K((-.018, .037, .230), (.018, .006, .017), .004, (0, 0, 26)), "dark"); c.add(K((-.021, .0425, .230), (.0125, .003, .0115), .002, (0, 0, 26)), "glow_blue")
def upper_leg(c, B, L, K):
    cloth = "cargo" if HANG else "jeans"; c.add(L((0, 0, 0), (0, 0, .43), .076, .054), cloth); c.add(B((0, .016, .15), (.078, .078, .19)), cloth, .04); c.add(B((0, -.02, .16), (.068, .066, .17)), cloth, .04); c.d += folds(c, .05, .0046, (1, 1, .6)); R = np.sqrt(c.x ** 2 + c.y ** 2); c.add(np.maximum(np.maximum(R - .087, .06 - R), np.abs(c.z - .175) - .014), "strap", .002)
    for x in both: c.add(K((x * .080, 0, .215), (.013, .043, .062), .009), cloth); c.add(K((x * .083, 0, .168), (.014, .046, .019), .006), cloth); c.add(B((x * .097, 0, .172), (.005,) * 3), "steel")
def lower_leg(c, B, L, K):
    cloth = "cargo" if HANG else "jeans"; plate = "steelplate" if HANG else "plate"; c.add(L((0, 0, 0), (0, 0, .425), .054, .042), cloth); c.add(B((0, -.018, .13), (.057, .060, .12)), cloth, .03); c.d += folds(c, .04, .0045, (1, 1, .5))
    c.add(np.maximum(B((0, .012, .005), (.066, .070, .074)), .016 - c.y), plate); c.add(np.maximum(B((0, .022, .005), (.044, .070, .050)), .02 - c.y), plate); R = np.sqrt(c.x ** 2 + c.y ** 2)
    for z in (-.022, .045): c.add(np.maximum(np.maximum(R - .064, .045 - R), np.abs(c.z - z) - .008), "strap", .002)
    c.add(np.maximum(np.maximum(R - .064 + .03 * (c.z - .1), .046 - R), np.maximum(np.abs(c.z - .205) - .100, .022 - c.y)) - .003, plate); c.add(np.maximum(np.maximum(R - .067 + .03 * (c.z - .1), .046 - R), np.maximum(np.abs(c.z - .205) - .080, .046 - c.y)) - .002, plate); c.add(L((0, 0, .315), (0, 0, .46), .058, .056), "rubber", .006)
    for i in range(3): c.add(np.maximum(np.maximum(R - .0615, .04 - R), np.abs(c.z - .335 - i * .036) - .0050), "strap", .002)
def hand(): # A glove that holds something that lies along z.
    c = Clay((-.085, -.085, -.085), (.085, .085, .10), .0014 * q); B, L, K = c.ball, c.bone, c.box; c.add(K((-.016, -.010, .012), (.022, .038, .046), .018), "glove"); c.add(B((-.004, -.026, -.004), (.032, .028, .046)), "glove", .015); c.add(L((-.004, -.018, -.055), (-.008, -.014, -.01), .033, .030), "glove", .02)
    for i in range(4):
        z = .050 - .0235 * i; r = .0122 - .0008 * abs(i - 1); a, b, d, e = (-.030, -.002, z), (-.034, .030, z), (-.008, .046, z - .001), (.018, .034, z - .002); c.add(L(a, b, r + .001, r), "glove", .008); c.add(L(b, d, r, r * .95), "glove", .003); c.add(L(d, e, r * .95, r * .86), "glove", .003); c.add(B((-.041, .022, z), (.0085, .0120, .0100)), "rubber" if HANG else "dark", .003); c.add(c.ring((-.021, .038, z), (.86, .5, 0), r * .98, .0022), "strap", .001)
    c.add(L((.008, -.016, -.020), (.030, .012, .010), .0150, .0135), "glove", .008); c.add(L((.030, .012, .010), (.026, .034, .034), .0132, .0115), "glove", .004); c.add(K((-.040, -.012, .012), (.006, .022, .034), .005), "steelplate" if HANG else "plate"); c.add(c.ring((-.004, -.018, -.052), (.05, .02, 1), .0345, .0060), "strap", .002); c.add(K((-.040, -.018, -.052), (.005, .012, .009), .003), "orange" if HANG else "red"); return c.mesh("hand", 330)
def boot(): # From the ankle, along z.
    c = Clay((-.095, -.115, -.12), (.095, .165, .215), .0021 * q); B, L, K = c.ball, c.bone, c.box; c.add(L((0, .13, -.004), (0, -.01, -.004), .058, .054), "rubber"); c.add(K((0, -.030, .045), (.050, .042, .118), .034), "rubber", .03); c.add(B((0, -.032, .115), (.056, .044, .062)), "rubber", .02); c.add(c.ring((0, .128, -.004), (0, 1, 0), .056, .010), "strap", .004)
    c.add(K((0, -.080, .048), (.058, .0135, .134), .012), "sole"); [c.cut(K((x * .06, -.092, -.06 + i * .036), (.022, .009, .007), .002)) for i in range(7) for x in both]; c.add(np.maximum(B((0, -.034, .118), (.0600, .0475, .0665)), .118 - c.z), "steel" if HANG else "dark")
    for i in range(4): y, z = .10 - .034 * i, .053 + max(0, i - 2) * .034; c.add(L((-.027, y, z), (.027, y - .008, z), .0052), "tape" if not HANG else "orange"); [c.add(B((x * .030, y - .002, z - .002), (.0065,) * 3), "steel") for x in both]
    c.add(K((0, .02, -.062), (.022, .055, .010), .008), "strap"); return c.mesh("boot", 260)

T = time.time(); parts = {}; parts["hips"] = hips(); parts["chest"] = chest(); parts["head"] = head()
parts["upper_arm"] = limb("upper_arm", .30, 160, upper_arm, .10); parts["lower_arm"] = limb("lower_arm", .30, 330, lower_arm, .085); parts["hand"] = hand(); parts["upper_leg"] = limb("upper_leg", .43, 170, upper_leg, .12); parts["lower_leg"] = limb("lower_leg", .425, 260, lower_leg, .10, (.05, .04)); parts["boot"] = boot()
print("clay", round(time.time() - T), "s;", {k: len(o[1].data.polygons) for k, o in parts.items()}, flush=True)

# -- The same soft light for both, from above and a little from the front, as they turn all the time.
s.world = bpy.data.worlds.new("w"); s.world.use_nodes = True; n, l = s.world.node_tree.nodes, s.world.node_tree.links; tc = n.new("ShaderNodeTexCoord"); sp = n.new("ShaderNodeSeparateXYZ"); l.new(tc.outputs["Generated"], sp.inputs[0]); rp = n.new("ShaderNodeMapRange"); rp.inputs[1].default_value = -1; rp.inputs[2].default_value = 1; l.new(sp.outputs[2], rp.inputs[0]); cr = n.new("ShaderNodeValToRGB"); l.new(rp.outputs[0], cr.inputs[0]); e = cr.color_ramp.elements
e[0].color = (.20, .13, .12, 1); e[1].color = (.62, .55, .95, 1); m = e.new(.5); m.color = (1.15, .62, .42, 1); m = e.new(.62); m.color = (.95, .62, .66, 1); l.new(cr.outputs[0], n["Background"].inputs[0]); n["Background"].inputs[1].default_value = .95
for way, power, col in (((-.5, .55, .8), 2.2, (1, .78, .55)), ((.6, -.5, .7), 1.3, (1, .62, .45))):
    la = bpy.data.lights.new("l", "SUN"); la.energy = power; la.color = col; la.angle = .5; o = bpy.data.objects.new("l", la); s.collection.objects.link(o); o.rotation_euler = Vector(way).to_track_quat("Z", "Y").to_euler()
s.render.engine = "CYCLES"; c = s.cycles; c.device = "CPU"; c.use_denoising = True; c.max_bounces = 4; c.sample_clamp_indirect = 3; s.view_settings.view_transform = "Standard"
def paper(a): a = a * 1.12; a = a * (1 + a * .12) / (1 + a * .55); return np.clip(a, 0, 1) ** (1 / 2.2)
def frame(o, ahead, up=(0, 1, 0)): f = Vector(P(ahead)).normalized(); u = Vector(P(up)); r = f.cross(u).normalized(); u = r.cross(f); return Matrix.Translation(P(o)) @ Matrix((r, f, u)).transposed().to_4x4()
if MODE == "look":
    for hi, lo in parts.values(): lo.hide_render = True
    def put(name, at, ahead=(0, 0, 1), up=(0, 1, 0)): o = parts[name][0]; q = bpy.data.objects.new(name, o.data); s.collection.objects.link(q); q.matrix_world = frame(at, ahead, up); q.location += Vector(shift)
    from PIL import Image
    for hi, lo in parts.values(): hi.hide_render = True
    for turn, shift in ((1, (0, 0, 0)), (-1, (1.0, 0, 0))):
        put("hips", (0, .93, 0)); put("chest", (0, 1.02, 0)); put("head", (0, 1.685, .015))
        for x in both: put("upper_arm", (x * .235, 1.42, 0), (x * .35, -.9, .1), (0, 0, 1)); put("lower_arm", (x * .335, 1.15, .03), (x * -.1, -.35, .9)); put("hand", (x * .305, 1.045, .30), (x * -.1, -.35, .9)); put("upper_leg", (x * .105, .93, 0), (x * .06, -1, .06), (0, 0, 1)); put("lower_leg", (x * .13, .505, .03), (x * .03, -1, -.05), (0, 0, 1)); put("boot", (x * .143, .092, .01))
        if turn < 0:
            for o in list(s.collection.objects):
                if o.name.split(".")[0] in parts and o.location.x > .5: o.matrix_world = Matrix.Translation((1, 0, 0)) @ Matrix.Rotation(math.pi, 4, "Z") @ Matrix.Translation((-1, 0, 0)) @ o.matrix_world
    cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); s.collection.objects.link(co); s.camera = co; co.location = (.5, 5.2, 1.15); co.rotation_euler = (Vector((.5, 0, .98) if len(sys.argv) < 6 else (0, 0, 1.67)) - co.location).to_track_quat("-Z", "Y").to_euler(); cam.lens = 46 if len(sys.argv) < 6 else 420; s.render.resolution_x, s.render.resolution_y = 1100, 1000; c.samples = 24; s.render.image_settings.file_format = "OPEN_EXR"; s.render.filepath = OUT + ".exr"; bpy.ops.render.render(write_still=True)
    q = bpy.data.images.load(OUT + ".exr"); a = np.empty(1100 * 1000 * 4, np.float32); q.pixels.foreach_get(a); Image.fromarray((paper(a.reshape(1000, 1100, 4)[::-1][..., :3]) * 255).astype("uint8")).save(OUT); print("render", round(time.time() - T)); sys.exit()

SIZE, S = int(sys.argv[4]), int(sys.argv[5]); low = [o[1] for o in parts.values()]
for o in bpy.data.objects: o.select_set(o in low)
glows = {o.name: [o.data.materials[q.material_index].name.startswith("glow_") for q in o.data.polygons] for o in low}; bpy.context.view_layer.objects.active = low[0]
bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.uv.smart_project(angle_limit=1.15, island_margin=0, area_weight=.4); bpy.ops.uv.select_all(action="SELECT"); bpy.ops.uv.average_islands_scale(); bpy.ops.object.mode_set(mode="OBJECT")
for name, o in zip(parts, low): # The face, and the arms that the player has before him, get the most.
    k = dict(head=2.0, lower_arm=2.0, hand=2.2, chest=1.05, upper_arm=.9, hips=.75, upper_leg=.7, lower_leg=.75, boot=.8)[name]
    a = np.empty(len(o.data.uv_layers.active.data) * 2, np.float32); o.data.uv_layers.active.data.foreach_get("uv", a); o.data.uv_layers.active.data.foreach_set("uv", a * k)
bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.uv.select_all(action="SELECT"); bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method="FRACTION", margin=2.2 / SIZE, shape_method="CONCAVE"); bpy.ops.object.mode_set(mode="OBJECT")
sheet = bpy.data.images.new("sheet", SIZE, SIZE, float_buffer=True, alpha=True); sheet.pixels.foreach_set(np.zeros(SIZE * SIZE * 4, np.float32)); sheet.update(); t = bpy.data.materials.new("bake"); t.use_nodes = True; q = t.node_tree.nodes.new("ShaderNodeTexImage"); q.image = sheet; t.node_tree.nodes.active = q
for o in low:
    o.data.materials.clear(); o.data.materials.append(t)
    for v in ("visible_camera", "visible_diffuse", "visible_glossy", "visible_transmission", "visible_shadow"): setattr(o, v, False)
c.samples = S; bk = s.render.bake; bk.use_selected_to_active = True; bk.margin = 0; bk.use_clear = False; bk.view_from = "ABOVE_SURFACE"
for hi, lo in parts.values(): hi.hide_render = True
for name, (hi, lo) in parts.items():
    hi.hide_render = False; big = .022 if name in ("chest", "hips", "head") else .012; bk.cage_extrusion = big; bk.max_ray_distance = big * 2.4
    if name in ("upper_arm", "lower_arm", "upper_leg", "lower_leg"): turn = Matrix.Rotation(0, 4, "X"); hi.matrix_world = lo.matrix_world = turn
    for o in bpy.data.objects: o.select_set(o in (hi, lo))
    bpy.context.view_layer.objects.active = lo; bpy.ops.object.bake(type="COMBINED"); hi.hide_render = True
print("bake", round(time.time() - T)); a = np.empty(SIZE * SIZE * 4, np.float32); sheet.pixels.foreach_get(a); np.save(OUT + ".npy", a.reshape(SIZE, SIZE, 4)[::-1]); out = {}; LONG = dict(upper_arm=.30, lower_arm=.30, upper_leg=.43, lower_leg=.425)
for name, o in zip(parts, low):
    me = o.data; uv = me.uv_layers.active.data; seen, corners, faces = {}, [], []; nor = me.corner_normals; L = LONG.get(name, 1)
    for q, g in zip(me.polygons, glows[o.name]):
        f = []
        for i in q.loop_indices:
            p = me.vertices[me.loops[i].vertex_index].co; w = nor[i].vector; k = tuple(round(v, 5) for v in (p.x, p.z, p.y / L, w.x, w.z, w.y, uv[i].uv.x, 1 - uv[i].uv.y)) + (int(g),)
            if k not in seen: seen[k] = len(corners); corners.append(k)
            f.append(seen[k])
        faces.append(f)
    out[name] = dict(corners=corners, faces=faces); print(name, len(faces), "triangles", len(corners), "corners")
json.dump(out, open(OUT + ".json", "w"))
