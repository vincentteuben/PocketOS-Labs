"""The refinery around the yard, in detail. Used by the layer close by (what the yard sees over its wall) and by the city of lights far away.
   Metres; x is right, y is ahead (z of the game), z is up."""
import bpy, math, random
from mathutils import Vector, Matrix

class Works:
    def __init__(self, seed=1):
        self.far = False; self.r = random.Random(seed); self.mats = {}; self.parts = {}; self.lights = []
    # -- Meshes are gathered per material: one object each, so that thousands of pipes stay quick.
    def add(self, mat, verts, faces):
        v, f, = self.parts.setdefault(mat, ([], []))
        o = len(v); v.extend(verts); f.extend([[i + o for i in q] for q in faces])
    def rings(self, mat, a, b, rings, sides=24):
        a, b = Vector(a), Vector(b); ax = (b - a); L = ax.length; ax.normalize()
        s = ax.cross(Vector((0, 0, 1)) if abs(ax.z) < .9 else Vector((1, 0, 0))).normalized(); o = ax.cross(s)
        v, f = [], []
        for at, r in rings:
            for i in range(sides):
                t = i * math.tau / sides; v.append(a + ax * (at * L) + (s * math.cos(t) + o * math.sin(t)) * r)
        for k in range(len(rings) - 1):
            for i in range(sides):
                j = (i + 1) % sides; f.append([k * sides + i, k * sides + j, (k + 1) * sides + j, (k + 1) * sides + i])
        f.append(list(range(sides))[::-1]); f.append([(len(rings) - 1) * sides + i for i in range(sides)])
        self.add(mat, v, f)
    def tube(self, mat, a, b, r, sides=10): self.rings(mat, a, b, [(0, r), (1, r)], sides)
    def pipe(self, mat, pts, r, sides=10):
        for a, b in zip(pts, pts[1:]): self.tube(mat, a, b, r, sides)
        for p in pts[1:-1]: self.ball(mat, p, r * 1.02, 10, 6)
    def ball(self, mat, m, r, sides=16, rings=9):
        m = Vector(m); v, f = [], []
        for y in range(rings + 1):
            u = y * math.pi / rings
            for x in range(sides):
                t = x * math.tau / sides; v.append(m + Vector((math.sin(u) * math.cos(t), math.sin(u) * math.sin(t), -math.cos(u))) * r)
        for y in range(rings):
            for x in range(sides): f.append([y * sides + x, y * sides + (x + 1) % sides, (y + 1) * sides + (x + 1) % sides, (y + 1) * sides + x])
        self.add(mat, v, f)
    def box(self, mat, m, h, turn=0):
        c, s = math.cos(turn), math.sin(turn); m = Vector(m); v = []
        for i in range(8):
            x, y, z = (h[0] if i & 1 else -h[0]), (h[1] if i & 2 else -h[1]), (h[2] if i & 4 else -h[2])
            v.append(m + Vector((x * c - y * s, x * s + y * c, z)))
        self.add(mat, v, [[0, 2, 3, 1], [4, 5, 7, 6], [0, 1, 5, 4], [2, 6, 7, 3], [0, 4, 6, 2], [1, 3, 7, 5]])
    def light(self, at, kind, size=.16):
        if self.far: size = max(size, math.hypot(at[0], at[1]) * .0019)
        self.lights.append((Vector(at), kind, size)); self.ball("glow_" + kind, at, size, 8, 5)

    # -- The things of a refinery.
    def rail(self, m, r, z, a0=0, a1=math.tau, n=28):
        for h, t in ((.55, .025), (1.1, .035)):
            pts = [(m[0] + r * math.cos(a0 + (a1 - a0) * i / n), m[1] + r * math.sin(a0 + (a1 - a0) * i / n), z + h) for i in range(n + 1)]
            for p, q in zip(pts, pts[1:]): self.tube("yellow", p, q, t, 5)
        for i in range(0, n + 1, 2):
            a = a0 + (a1 - a0) * i / n; x, y = m[0] + r * math.cos(a), m[1] + r * math.sin(a); self.tube("yellow", (x, y, z), (x, y, z + 1.1), .03, 5)
    def platform(self, m, r, wide, z, a0=0, a1=math.tau, lights=3, kind="sodium"):
        n = 28; v, f = [], []
        for i in range(n + 1):
            a = a0 + (a1 - a0) * i / n
            for rr, zz in ((r, z), (r + wide, z), (r + wide, z - .18), (r, z - .18)): v.append((m[0] + rr * math.cos(a), m[1] + rr * math.sin(a), zz))
        for i in range(n):
            for k in range(4): f.append([i * 4 + k, i * 4 + (k + 1) % 4, i * 4 + 4 + (k + 1) % 4, i * 4 + 4 + k])
        self.add("dark", v, f); self.rail(m, r + wide - .05, z, a0, a1, n)
        for i in range(8):
            a = a0 + (a1 - a0) * (i + .5) / 8; self.tube("dark", (m[0] + r * math.cos(a), m[1] + r * math.sin(a), z - .9), (m[0] + (r + wide) * math.cos(a), m[1] + (r + wide) * math.sin(a), z - .15), .05, 5)
        for i in range(lights):
            a = a0 + (a1 - a0) * (i + self.r.random() * .7 + .15) / lights; self.light((m[0] + (r + wide * .9) * math.cos(a), m[1] + (r + wide * .9) * math.sin(a), z + 1.9), kind)
            self.tube("dark", (m[0] + (r + wide * .9) * math.cos(a), m[1] + (r + wide * .9) * math.sin(a), z), (m[0] + (r + wide * .9) * math.cos(a), m[1] + (r + wide * .9) * math.sin(a), z + 1.85), .035, 5)
    def ladder(self, a, b, out):
        a, b, out = Vector(a), Vector(b), Vector(out).normalized(); side = out.cross(Vector((0, 0, 1)))
        for x in (-.25, .25): self.tube("yellow", a + side * x, b + side * x, .03, 5)
        n = int((b - a).length / .45)
        for i in range(n): p = a + (b - a) * (i / n); self.tube("yellow", p - side * .25, p + side * .25, .02, 4)
        for i in range(2, int((b - a).length / 1.2)): # The cage around it.
            p = a + Vector((0, 0, i * 1.2)); last = None
            for k in range(7):
                t = math.pi * k / 6; q = p + side * (.38 * math.cos(t)) + out * (.7 * math.sin(t)); 
                if last is not None: self.tube("yellow", last, q, .022, 4)
                last = q
    def toward(self, m): return math.atan2(-m[1], -m[0])        # To the yard.
    def chimney(self, x, y, high, r, burns=False):
        m = (x, y); R = lambda t: r * (1 - .42 * t)
        self.rings("stripes", (x, y, 0), (x, y, high), [(t / 24, R(t / 24)) for t in range(25)], 40)
        a = self.toward(m)
        for t in (.5, .8, .965): self.platform(m, R(t), .9, high * t, lights=4, kind="red" if t > .6 else "sodium")
        b = a + .5; self.ladder((x + (R(0) + .1) * math.cos(b), y + (R(0) + .1) * math.sin(b), 0), (x + (R(1) + .1) * math.cos(b), y + (R(1) + .1) * math.sin(b), high), (math.cos(b), math.sin(b), 0))
        self.rings("dark", (x, y, high - .1), (x, y, high + .5), [(0, R(1) * 1.03), (1, R(1) * 1.03)], 32)
        for k in range(3): self.tube("steel", (x + R(0) * math.cos(a - .7 - k * .15), y + R(0) * math.sin(a - .7 - k * .15), 0), (x + R(1) * 1.05 * math.cos(a - .7 - k * .15), y + R(1) * 1.05 * math.sin(a - .7 - k * .15), high * .95), .09, 7)
        if burns: self.rings("dark", (x, y, high + .4), (x, y, high + 1.4), [(0, R(1) * .7), (.8, R(1) * .8), (1, R(1) * .95)], 24)
    def column(self, x, y, high, r):
        m = (x, y); rr = [(0, r * 1.15), (.05, r * 1.1), (.07, r)]
        for i in range(1, 8): t = .07 + i * .11; rr += [(t - .004, r), (t - .003, r * 1.05), (t + .003, r * 1.05), (t + .004, r)]
        rr += [(.93, r), (.96, r * .86), (.985, r * .5), (1, r * .1)]
        self.rings("insulated", (x, y, 0), (x, y, high), rr, 32)
        a = self.toward(m)
        for i in range(5):
            z = high * (.18 + .18 * i); s = a - 1.9 + i * .5; self.platform(m, r, .95, z, s, s + 3.7, lights=3, kind=("sodium", "white", "sodium", "cyan", "sodium")[i])
            b = a - .55 + (i % 2) * 1.0; p = (x + (r + .15) * math.cos(b), y + (r + .15) * math.sin(b)); self.ladder((*p, z - high * .18), (*p, z + 1), (math.cos(b), math.sin(b), 0))
        for k, (o, rad, top) in enumerate(((.9, .24, 1.05), (1.35, .15, .9), (-1.0, .19, .82), (-1.4, .11, .66))):
            b = a + o; d = r + .35 + rad; q = (x + d * math.cos(b), y + d * math.sin(b)); z = high * top
            self.pipe("steel" if k % 2 else "rust", [(*q, 0), (*q, z), (x + r * .3 * math.cos(b), y + r * .3 * math.sin(b), z)] + ([(x, y, high)] if k == 0 else []), rad, 12)
            for h in range(2, int(z / 2.4)): self.rings("dark", (*q, h * 2.4), (*q, h * 2.4 + .12), [(0, rad * 1.35), (1, rad * 1.35)], 12)
        self.light((x, y, high + 1.2), "red", .2); self.tube("steel", (x, y, high), (x, y, high + 1.2), .05, 5)
    def tank(self, x, y, r, high):
        m = (x, y); self.rings("tank", (x, y, 0), (x, y, high * 1.09), [(0, r), (.915, r), (.92, r * 1.012), (.93, r * 1.012), (.932, r * .99), (.97, r * .6), (1, r * .05)], 72)
        self.rail(m, r * .985, high, n=72); a = self.toward(m)
        steps = int(high / .22)
        for i in range(steps): # A stair around it.
            t = a - .8 + i * .28 / r; z = i * .22; self.box("dark", (x + (r + .5) * math.cos(t), y + (r + .5) * math.sin(t), z), (.45, .15, .03), t)
            if i % 4 == 0: self.tube("yellow", (x + (r + .93) * math.cos(t), y + (r + .93) * math.sin(t), z), (x + (r + .93) * math.cos(t), y + (r + .93) * math.sin(t), z + 1.1), .03, 5)
            t2 = t + .28 / r; self.tube("yellow", (x + (r + .93) * math.cos(t), y + (r + .93) * math.sin(t), z + 1.1), (x + (r + .93) * math.cos(t2), y + (r + .93) * math.sin(t2), z + 1.32), .035, 5)
        for i in range(7): t = a - 1.3 + i * .43; self.light((x + (r + .25) * math.cos(t), y + (r + .25) * math.sin(t), high + .8), "sodium" if i % 3 else "white")
        for k in range(3): t = a + .9 + k * .05; self.pipe("rust" if k else "steel", [(x + (r + .3) * math.cos(t), y + (r + .3) * math.sin(t), 0), (x + (r + .3) * math.cos(t), y + (r + .3) * math.sin(t), high + .9), (x + (r - 1.5) * math.cos(t), y + (r - 1.5) * math.sin(t), high + .9), (x + (r - 1.5) * math.cos(t), y + (r - 1.5) * math.sin(t), high)], .12, 8)
    def sphere(self, x, y, r):
        z = r * 1.5; self.ball("white", (x, y, z), r, 56, 32); m = (x, y); a = self.toward(m)
        for i in range(12):
            t = i * math.tau / 12; p = (x + r * 1.0 * math.cos(t), y + r * 1.0 * math.sin(t)); self.tube("white", (*p, 0), (*p, z), .2, 10)
            t2 = t + math.tau / 12; q = (x + r * math.cos(t2), y + r * math.sin(t2))
            self.tube("steel", (*p, .5), (*q, z - .8), .05, 6); self.tube("steel", (*q, .5), (*p, z - .8), .05, 6)
        self.platform(m, r * .25, r * .22, z + r + .15, lights=3, kind="white"); self.platform(m, r * 1.0, .7, z, lights=7)
        for i in range(26): # A stair over its back.
            t = .02 + i * 1.32 / 26; p = Vector((x + (r + .3) * math.cos(t) * math.cos(a + .5), y + (r + .3) * math.cos(t) * math.sin(a + .5), z + (r + .3) * math.sin(t))); self.box("yellow", p, (.18, .5, .03), a + .5)
        self.pipe("rust", [(x, y, z + r), (x, y, z + r + 1.4), (x + r * 1.4 * math.cos(a + 1.5), y + r * 1.4 * math.sin(a + 1.5), z + r + 1.4), (x + r * 1.4 * math.cos(a + 1.5), y + r * 1.4 * math.sin(a + 1.5), 0)], .16, 10)
    def rack(self, a, b, z, rows=2, width=4):
        """A bridge of pipes from a to b."""
        a, b = Vector((*a, 0)), Vector((*b, 0)); way = (b - a).normalized(); side = Vector((-way.y, way.x, 0)); L = (b - a).length
        mats = ["rust", "steel", "insulated", "steel", "rust", "orange", "insulated"]
        for row in range(rows):
            h = z + row * 1.7
            for i in range(7):
                rad = self.r.choice((.12, .16, .22, .3)); p = side * (-width / 2 + width * (i + .5) / 7) + Vector((0, 0, h + rad)); self.tube(mats[(i + row * 3) % 7], a + p, b + p, rad, 10)
        n = int(L / 6)
        for i in range(n + 1):
            p = a + way * (L * i / n); turn = math.atan2(way.y, way.x)
            for s in (-1, 1): self.box("rust", p + side * (s * width * .52) + Vector((0, 0, (z + rows * 1.7) / 2)), (.12, .12, (z + rows * 1.7) / 2), turn)
            for row in range(rows + 1): self.box("rust", p + Vector((0, 0, z + row * 1.7 - .12)), (.1, width * .56, .12), turn)
            if i % 2: self.light(p + side * width * .55 + Vector((0, 0, z + rows * 1.7 + .4)), "sodium" if i % 4 == 1 else "cyan")
            if i < n: q = a + way * (L * (i + 1) / n); self.tube("rust", p + side * width * .52 + Vector((0, 0, z)), q + side * width * .52 + Vector((0, 0, z + rows * 1.7)), .06, 6)
    def lattice(self, x, y, w, high, arms=0, mat="steel", top="red"):
        """A tower of steel rods: a flare, a mast or a crane."""
        n = max(3, int(high / (w * 1.1)))
        def corner(k, t): s = w * (1 - .55 * t) / 2; return Vector((x + (s if k in (0, 1) else -s), y + (s if k in (1, 2) else -s), high * t))
        for i in range(n):
            t, u = i / n, (i + 1) / n
            for k in range(4):
                self.tube(mat, corner(k, t), corner(k, u), .09, 6); self.tube(mat, corner(k, t), corner((k + 1) % 4, u), .05, 5); self.tube(mat, corner((k + 1) % 4, t), corner(k, u), .05, 5); self.tube(mat, corner(k, u), corner((k + 1) % 4, u), .05, 5)
        self.light((x, y, high + .4), top, .22)
    def frame(self, x, y, w, d, floors, step=4.2, turn=0):
        """An open building of steel with vessels, fans and lamps on its floors."""
        c, s = math.cos(turn), math.sin(turn); P = lambda a, b, z: Vector((x + a * c - b * s, y + a * s + b * c, z))
        nx, ny = max(2, int(w / 4)), max(2, int(d / 4))
        for i in range(nx + 1):
            for j in range(ny + 1): self.box("rust", P(-w / 2 + w * i / nx, -d / 2 + d * j / ny, floors * step / 2), (.14, .14, floors * step / 2), turn)
        for f in range(1, floors + 1):
            z = f * step; self.box("dark", P(0, 0, z), (w / 2 + .3, d / 2 + .3, .12), turn)
            for (a, b, e, g) in ((-w / 2, -d / 2, w / 2, -d / 2), (w / 2, -d / 2, w / 2, d / 2), (w / 2, d / 2, -w / 2, d / 2), (-w / 2, d / 2, -w / 2, -d / 2)):
                for h in (.55, 1.1): self.tube("yellow", P(a, b, z + h), P(e, g, z + h), .035, 5)
                self.tube("rust", P(a, b, z - step), P(e, g, z), .07, 6)
            for i in range(nx + 1): self.light(P(-w / 2 + w * i / nx, -d / 2 - .1, z - .5), self.r.choice(("sodium", "sodium", "white", "cyan"))); self.light(P(-w / 2 + w * i / nx, d / 2 + .1, z - .5), self.r.choice(("sodium", "white", "sodium")))
            if f == floors: break
            for i in range(nx):
                a = -w / 2 + w * (i + .5) / nx; k = self.r.random(); m = self.r.choice(("insulated", "steel", "white", "orange", "tank"))
                if k < .4: self.rings(m, P(a, -d / 2 + .9, z + 1.2), P(a, d / 2 - .9, z + 1.2), [(0, .3), (.04, .85), (.96, .85), (1, .3)], 20)
                elif k < .75: self.rings(m, P(a, 0, z + .1), P(a, 0, z + step * .8), [(0, .9), (.85, .9), (.95, .6), (1, .1)], 20)
                else: self.box(m, P(a, 0, z + 1.1), (1.2, d * .35, 1), turn)
        for k in range(6): a = -w / 2 + w * self.r.random(); q = P(a, -d / 2 - .4, 0); self.tube(self.r.choice(("steel", "rust")), q, q + Vector((0, 0, floors * step * (.5 + .6 * self.r.random()))), .1 + .12 * self.r.random(), 9)

    # -- Materials, and everything into the scene.
    def material(self, name):
        m = bpy.data.materials.new(name); m.use_nodes = True; n, l = m.node_tree.nodes, m.node_tree.links; b = n["Principled BSDF"]
        if name.startswith("glow_"):
            col, power = dict(sodium=((1, .40, .07), 3.4), white=((1, .80, .5), 3), cyan=((.22, .8, 1), 2.4), red=((1, .05, .03), 2.6))[name[5:]]
            b.inputs["Emission Color"].default_value = (*col, 1); b.inputs["Emission Strength"].default_value = power; m.cycles.emission_sampling = "NONE"; return m
        col, rough, metal, rust = dict(steel=((.42, .44, .48), .38, .85, .25), insulated=((.62, .63, .66), .33, .9, .18), rust=((.30, .13, .06), .75, .2, .8), dark=((.05, .05, .06), .6, .5, .3), yellow=((.75, .42, .03), .5, 0, .3),
            white=((.74, .73, .70), .42, 0, .28), tank=((.60, .56, .48), .5, 0, .42), orange=((.7, .2, .03), .5, 0, .35), stripes=((.7, .68, .65), .6, 0, .3), ground=((.12, .085, .075), .9, 0, .5))[name]
        b.inputs["Roughness"].default_value = rough; b.inputs["Metallic"].default_value = metal
        geo = n.new("ShaderNodeNewGeometry"); mp = n.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1, 1, .16); l.new(geo.outputs["Position"], mp.inputs[0])
        t = n.new("ShaderNodeTexNoise"); t.inputs["Scale"].default_value = .9; t.inputs["Detail"].default_value = 9; t.inputs["Roughness"].default_value = .68; l.new(mp.outputs[0], t.inputs["Vector"])
        ramp = n.new("ShaderNodeValToRGB"); e = ramp.color_ramp.elements; e[0].position = .60 - .25 * rust; e[1].position = .74 - .2 * rust; l.new(t.outputs[0], ramp.inputs[0])
        base = n.new("ShaderNodeRGB"); base.outputs[0].default_value = (*col, 1); base = base.outputs[0]
        if name == "stripes": # Red and white from halfway up, as in the game.
            sp = n.new("ShaderNodeSeparateXYZ"); l.new(geo.outputs["Position"], sp.inputs[0]); wv = n.new("ShaderNodeMath"); wv.operation = "MODULO"; wv.inputs[1].default_value = 5.2; l.new(sp.outputs[2], wv.inputs[0])
            gt = n.new("ShaderNodeMath"); gt.operation = "GREATER_THAN"; gt.inputs[1].default_value = 2.6; l.new(wv.outputs[0], gt.inputs[0]); mx = n.new("ShaderNodeMix"); mx.data_type = "RGBA"; l.new(gt.outputs[0], mx.inputs[0]); mx.inputs[6].default_value = (.7, .68, .65, 1); mx.inputs[7].default_value = (.55, .045, .025, 1); base = mx.outputs[2]
        if name in ("tank", "white"): # Plates with seams.
            br = n.new("ShaderNodeTexBrick"); br.inputs["Scale"].default_value = .5; br.inputs["Mortar Size"].default_value = .008; br.inputs["Color1"].default_value = (*col, 1); br.inputs["Color2"].default_value = (*[c * .86 for c in col], 1); br.inputs["Mortar"].default_value = (*[c * .4 for c in col], 1)
            an = n.new("ShaderNodeVectorMath"); an.operation = "MULTIPLY"; an.inputs[1].default_value = (1, 1, 1); sp = n.new("ShaderNodeSeparateXYZ"); l.new(geo.outputs["Position"], sp.inputs[0]); ad = n.new("ShaderNodeMath"); l.new(sp.outputs[0], ad.inputs[0]); l.new(sp.outputs[1], ad.inputs[1])
            cb = n.new("ShaderNodeCombineXYZ"); l.new(ad.outputs[0], cb.inputs[0]); l.new(sp.outputs[2], cb.inputs[1]); l.new(cb.outputs[0], br.inputs["Vector"]); base = br.outputs[0]
        mx = n.new("ShaderNodeMix"); mx.data_type = "RGBA"; l.new(ramp.outputs[0], mx.inputs[0]); l.new(base, mx.inputs[6]); mx.inputs[7].default_value = (.16, .065, .03, 1); l.new(mx.outputs[2], b.inputs["Base Color"])
        if metal: sub = n.new("ShaderNodeMath"); sub.operation = "MULTIPLY_ADD"; l.new(ramp.outputs[0], sub.inputs[0]); sub.inputs[1].default_value = -metal; sub.inputs[2].default_value = metal; l.new(sub.outputs[0], b.inputs["Metallic"])
        return m
    def hazed(self, m):
        """Far away things go up in the evening: half the sky behind them, half light in the air."""
        n, l = m.node_tree.nodes, m.node_tree.links; out = n["Material Output"]; shader = n["Principled BSDF"].outputs[0]
        geo = n.new("ShaderNodeNewGeometry"); ln = n.new("ShaderNodeVectorMath"); ln.operation = "LENGTH"; l.new(geo.outputs["Position"], ln.inputs[0])
        mr = n.new("ShaderNodeMapRange"); l.new(ln.outputs["Value"], mr.inputs[0]); mr.inputs[1].default_value = 80; mr.inputs[2].default_value = 520; mr.inputs[3].default_value = .08; mr.inputs[4].default_value = .74
        em = n.new("ShaderNodeEmission"); em.inputs[0].default_value = (.34, .10, .13, 1); em.inputs[1].default_value = .8; tr = n.new("ShaderNodeBsdfTransparent"); hz = n.new("ShaderNodeMixShader"); hz.inputs[0].default_value = .5; l.new(tr.outputs[0], hz.inputs[1]); l.new(em.outputs[0], hz.inputs[2])
        lp = n.new("ShaderNodeLightPath"); mu = n.new("ShaderNodeMath"); mu.operation = "MULTIPLY"; l.new(mr.outputs[0], mu.inputs[0]); l.new(lp.outputs["Is Camera Ray"], mu.inputs[1])
        mx = n.new("ShaderNodeMixShader"); l.new(mu.outputs[0], mx.inputs[0]); l.new(shader, mx.inputs[1]); l.new(hz.outputs[0], mx.inputs[2]); l.new(mx.outputs[0], out.inputs[0])
        return m
    def build(self, scene):
        for name, (v, f) in self.parts.items():
            me = bpy.data.meshes.new(name); me.from_pydata([tuple(p) for p in v], [], f); me.update()
            if name in ("insulated", "steel", "rust", "stripes", "tank", "white", "orange") or name.startswith("glow"): me.shade_smooth(); me.set_sharp_from_angle(angle=.7)
            o = bpy.data.objects.new(name, me); me.materials.append(self.hazed(self.material(name)) if self.far and not name.startswith("glow") else self.material(name)); scene.collection.objects.link(o)
        kinds = dict(sodium=((1, .45, .1), 1), white=((1, .85, .62), .8), cyan=((.25, .85, 1), .8), red=((1, .08, .04), .8))
        return kinds
