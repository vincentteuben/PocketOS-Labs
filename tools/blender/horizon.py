"""The sky of a field and all that lies behind its wall, in one picture: horizon.py <layout.json> <width> <samples> <out folder>
   Gives <out>/sky<field>.npy, the light for the yard, and <out>/sky<field>.webp, the picture of the page.
   Everything stands 27 metres away or more, so it needs no depth: the game puts the picture around the eye."""
import sys, math, json, random, time, os
import bpy, numpy as np
from mathutils import Vector
from scipy import ndimage as nd
from PIL import Image
from works import Works
LAY, W, S, OUT = json.load(open(sys.argv[1])), int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
FIELD = LAY["field"]; LOW, TOP = -.12, 1.45; H = round(W / math.tau * (TOP - LOW)); r = random.Random(FIELD * 7 + 3); rng = np.random.default_rng(FIELD * 5 + 1)
sun = np.array([LAY["sun"][0][0], LAY["sun"][0][2], LAY["sun"][0][1]]); light = np.array(LAY["sun"][1]); SKY = [np.array(c) for c in LAY["sky"][:4]]; GLOW = np.array(LAY["sky"][4]); NIGHT = FIELD in (2, 4)
def ease(t): t = np.clip(t, 0, 1); return t * t * (3 - 2 * t)
def mix(a, b, t): return a + (b - a) * np.asarray(t)[..., None]
def sky_light(way): # As Air::sky_light in canvas.cpp.
    up = np.clip(way[..., 2], 0, 1); c = mix(SKY[0], SKY[1], ease(up * 3.6)); c = mix(c, SKY[2], ease(up * 2.2 - .25)); c = mix(c, SKY[3], ease(up * 1.5 - .45))
    flat = sun[:2] / np.linalg.norm(sun[:2]); at = way[..., :2] / np.maximum(1e-6, np.linalg.norm(way[..., :2], axis=-1, keepdims=True)); toward = np.clip(at @ flat * .5 + .5, 0, 1)
    return c * (.62 + .48 * toward)[..., None] + GLOW * (toward ** 7 * (1 - up) ** 3.5)[..., None]

# -- The clouds: a layer far above, with noise as its thickness. How much of it lies between a place and the sun tells how dark it is.
N = 2048
def cloudy(power, seed): # A tile of noise that goes on for ever.
    g = np.random.default_rng(seed); f = np.hypot(np.fft.fftfreq(N)[:, None], np.fft.rfftfreq(N)[None]) * N; f[0, 0] = 1; a = np.fft.irfft2(np.fft.rfft2(g.standard_normal((N, N))) * f ** -power * (f > 1.5), (N, N)); return (a - a.mean()) / a.std()
up = TOP + (LOW - TOP) * (np.arange(H) + .5) / H; turn = (np.arange(W) + .5) / W * math.tau
way = np.stack([np.sin(turn)[None] * np.cos(up)[:, None], np.cos(turn)[None] * np.cos(up)[:, None], np.repeat(np.sin(up)[:, None], W, 1)], -1)
KIND = {1: dict(cover=-.25, soft=1.3, dark=(.33, .40, .52), lit=(1.25, 1.12, .92), size=62, long=1.0, much=.95), 2: dict(cover=.35, soft=1.6, dark=(.012, .022, .045), lit=(.14, .20, .30), size=48, long=1.7, much=.85),
        3: dict(cover=.12, soft=1.4, dark=(.24, .16, .30), lit=(1.35, .66, .46), size=60, long=2.3, much=.92), 4: dict(cover=.15, soft=1.3, dark=(.030, .016, .052), lit=(.30, .12, .24), size=52, long=1.3, much=.9)}[FIELD]
big, fine = cloudy(1.75, 11 + FIELD), cloudy(1.45, 31 + FIELD); lay = 1 / (np.maximum(way[..., 2], 0) + .10); px, py = way[..., 0] * lay, way[..., 1] * lay
def tile(a, y, x): return nd.map_coordinates(a, [y % N, x % N], order=1, mode="grid-wrap")
def thick(x, y): y, x = y * KIND["size"] * KIND["long"], x * KIND["size"]; return tile(big, y, x) * .8 + tile(fine, y * 2.3, x * 2.3) * .32 - KIND["cover"]
d = thick(px, py); body = ease(d / KIND["soft"] * .9 + .05); shade = np.zeros_like(d); flat = sun[:2] / max(.3, sun[2])
for i in range(1, 9): shade += np.maximum(0, thick(px + flat[0] * i * .035, py + flat[1] * i * .035)) * .125
near = np.clip(way @ sun, 0, 1); lit = np.exp(-shade * 1.9) * (.55 + .45 * near ** 2) + near ** 8 * .35 * np.exp(-d.clip(0) * .8); sky = np.clip(sky_light(way), 0, 4) ** 2.2
c = mix(np.array(KIND["dark"]), np.array(KIND["lit"]), np.clip(lit, 0, 1.25)); c = c * (.75 + .25 * ease(way[..., 2] * 4))[..., None]
sky_clear = sky.copy(); sky = mix(sky, c, body * KIND["much"] * ease(way[..., 2] * 9 + .05)); sky = mix(sky, sky_clear, ease(1 - way[..., 2] / .12) * .75) # In the haze.
if NIGHT or FIELD == 3: # Stars, and a moon with a glow.
    star = np.zeros((H, W)); n = W // (2 if NIGHT else 14); star[(rng.random(n) * H * .85).astype(int), rng.integers(0, W, n)] = rng.random(n) ** 5; sky += (star * (1 - body) ** 2 * ease(way[..., 2] * 3))[..., None] * np.array([.7, .8, 1]) * (1.3 if NIGHT else .5)
if NIGHT:
    disc = ease((near - math.cos(.040)) / .00008); face = np.clip(.75 + .22 * nd.map_coordinates(fine, [(way[..., 2] * 900) % N, (way[..., 0] * 900) % N], order=1, mode="grid-wrap"), .3, 1.2); sky = mix(sky, np.array([.95, .97, 1.0]) * face[..., None], disc * (1 - body * .55)); sky += (near ** 260 * .16 + near ** 24 * .045)[..., None] * np.array([.6, .8, 1.1])
else:
    sky += (near ** 30 * .20 + near ** 260 * .6)[..., None] * light / light.max() * (1 - body * .6)[..., None]; sky = mix(sky, np.array([1.9, 1.6, 1.15]), ease((near - .99935) / .0003) * (1 - body * .7))
sky = sky.astype(np.float32)

# -- What stands there.
bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; w = Works(FIELD); EYE = 2.2
SOLID = {} # Materials: colour, roughness, metal, how much its colour changes from place to place.
def at(a, dist, high=0): return Vector((dist * math.sin(a), dist * math.cos(a), high))
def ground(height, inner, outer, mat, rings=70, parts=360):
    v, f = [], []
    for i in range(rings + 1):
        q = inner * (outer / inner) ** (i / rings)
        for k in range(parts): a = k * math.tau / parts; v.append(at(a, q, height(a, q)))
    for i in range(rings):
        for k in range(parts): j = (k + 1) % parts; f.append([i * parts + k, i * parts + j, (i + 1) * parts + j, (i + 1) * parts + k])
    w.add(mat, v, f)
def bumps(a, q, size, seed=0): x, y = q * math.sin(a) / size, q * math.cos(a) / size; return float(nd.map_coordinates(big, [[(y * 26 + seed * 300) % N], [(x * 26 + seed * 170) % N]], order=1, mode="grid-wrap")[0])
def rough_rock(m, size, mat): # A stone with flat sides.
    n = 9; v, f = [], []; k = [.72 + .5 * r.random() for _ in range(n * 6)]
    for i in range(6):
        u = i / 5 * math.pi * .56
        for j in range(n): t = j * math.tau / n + i * .3; e = k[i * n + j] * size; v.append(Vector(m) + Vector((math.cos(t) * math.cos(u) * e, math.sin(t) * math.cos(u) * e, math.sin(u) * e * .9 - size * .15)))
    for i in range(5):
        for j in range(n): g = (j + 1) % n; f.append([i * n + j, i * n + g, (i + 1) * n + g, (i + 1) * n + j])
    w.add(mat, v, f)
def palm(m, high, lean=0., mat="leaf"):
    m = Vector(m); a = r.random() * 6.3; pts = [m + Vector((math.cos(a) * lean * t * t, math.sin(a) * lean * t * t, high * t)) for t in (0, .2, .4, .6, .8, 1)]
    for i, (p, q) in enumerate(zip(pts, pts[1:])): w.tube("bark", p, q, .26 - .025 * i, 9)
    top = pts[-1]
    for i in range(20):
        b = i * math.tau / 20 * 1.02 + r.random() * .3; rise = r.random() * 1.1 - .25; L = high * .30 * (.85 + .4 * r.random()) + 1; v, f = [], []; side = Vector((-math.sin(b), math.cos(b), 0)); go = Vector((math.cos(b), math.sin(b), 0)); spine = [top + go * (L * t) + Vector((0, 0, L * (rise * t - 1.05 * t * t))) for t in [j / 12 for j in range(13)]]
        for j in range(12): # Every leaf is a row of blades that hang together.
            p, q = spine[j], spine[j + 1]; wide = L * .17 * math.sin(math.pi * min(1, j / 12 * .85 + .14))
            for sg in (-1, 1): o = len(v); m2 = side * (sg * wide * .55) - Vector((0, 0, wide * .22)); v += [p, q, q + m2, p + m2 + go * (L * .02), p + side * (sg * wide) + go * (L * .085) - Vector((0, 0, wide * .7))]; f += [[o, o + 1, o + 2, o + 3], [o + 3, o + 2, o + 4]]
        w.add(mat, v, f)
def house(m, wide, deep, high, turn, colour, lit=.5, gable=True):
    c, q = math.cos(turn), math.sin(turn); P = lambda x, y, z: Vector((m[0] + x * c - y * q, m[1] + x * q + y * c, m[2] + z)); w.box(colour, P(0, 0, high / 2), (wide / 2, deep / 2, high / 2), turn)
    if gable:
        for i, k in enumerate((.98, .74, .5, .26)): w.box(colour, P(0, 0, high + .55 + i * .95), (wide * k / 2, deep / 2, .5), turn); w.box("trim", P(0, 0, high + 1.02 + i * .95), (wide * k / 2 + .12, deep / 2 + .12, .09), turn)
        w.box("roof", P(0, 0, high + 1.4), (wide * .36, deep * .49, 1.5), turn)
    else: w.box("trim", P(0, 0, high), (wide / 2 + .2, deep / 2 + .2, .22), turn)
    n = max(1, int(wide / 2.1)); fl = max(1, int(high / 3))
    for sg in (-1, 1):
        for i in range(n):
            for j in range(fl):
                x = -wide / 2 + wide * (i + .5) / n; z = high * (j + .52) / fl; on = r.random() < lit; w.box("trim", P(x, sg * (deep / 2 + .03), z), (.62, .05, .98), turn); w.box(r.choice(("glow_warm",) * 7 + ("glow_pink", "glow_cyan")) if on else "glass", P(x, sg * (deep / 2 + .07), z), (.48, .04, .84), turn)
def crane(m, high, reach, turn, mat="craneyellow"): # One of the harbour: four legs, a long arm and a cabin.
    c, q = math.cos(turn), math.sin(turn); P = lambda x, y, z: Vector((m[0] + x * c - y * q, m[1] + x * q + y * c, m[2] + z)); h = high
    for x in (-6, 6):
        for y in (-5, 5): w.box(mat, P(x, y, h * .3), (.55, .55, h * .3), turn)
        w.box(mat, P(x, 0, h * .3), (.4, 5, .5), turn); w.box(mat, P(x, 0, h * .6), (.6, 5.5, .7), turn); w.tube(mat, P(x, -5, h * .1), P(x, 5, h * .3), .22, 6)
    w.box(mat, P(0, 0, h * .62), (6.5, 5.5, .6), turn); w.box("dark", P(-3, 0, h * .7), (3.4, 2.6, h * .06), turn)
    for y in (-1.6, 1.6): w.tube(mat, P(-reach * .35, y, h * .78), P(reach, y, h * .78), .28, 6); w.tube(mat, P(-reach * .35, y, h * .84), P(reach, y, h * .80), .18, 6); w.tube(mat, P(0, y, h * .62), P(0, 0, h), .3, 6); w.tube(mat, P(0, 0, h), P(reach * .75, y, h * .80), .12, 5); w.tube(mat, P(0, 0, h), P(-reach * .34, y, h * .82), .12, 5)
    for i in range(14): x = -reach * .35 + reach * 1.35 * i / 14; w.tube(mat, P(x, 1.6, h * .78), P(x + reach * .048, 1.6, h * .83), .09, 5); w.tube(mat, P(x, -1.6, h * .78), P(x + reach * .048, 1.6, h * .78), .09, 5)
    w.box("ship", P(reach * .22, 0, h * .74), (1.6, 1.6, 1.5), turn); x = reach * r.uniform(.45, .8); w.tube("dark", P(x, 0, h * .78), P(x, 0, h * .4), .07, 5); w.box("dark", P(x, 0, h * .4), (.6, .6, 1), turn)
    w.light(P(0, 0, h + .8), "red", .5); w.light(P(reach, 0, h * .81 + .6), "red", .45)
    for x in (-5, 0, 6, reach * .4, reach * .7): w.light(P(x, -2.4, h * (.6 if abs(x) < 7 else .76)), "white", .42)
def ship(m, long, wide, high, turn, colour):
    c, q = math.cos(turn), math.sin(turn); P = lambda x, y, z: Vector((m[0] + x * c - y * q, m[1] + x * q + y * c, m[2] + z)); L = long / 2; shape = [(-L, .35), (-L * .93, .85), (-L * .5, 1), (L * .45, 1), (L * .8, .72), (L * 1.0, .05)]
    for z0, z1, k0, k1, mat in ((-1, high * .32, .86, .95, "keel"), (high * .32, high, .95, 1.06, colour)):
        v, f = [], []; n = len(shape)
        for z, k in ((z0, k0), (z1, k1)):
            for sg in (1, -1):
                for x, b in (shape if sg > 0 else shape[::-1]): v.append(P(x * (1 + (k - .9) * .35), sg * b * wide / 2 * k, z + (1.5 * max(0, x / L) ** 3 if z == high else 0)))
        m2 = n * 2
        for i in range(m2): j = (i + 1) % m2; f.append([i, j, m2 + j, m2 + i])
        f.append(list(range(m2, m2 * 2))); w.add(mat, v, f)
    for i in range(4): w.box("cabin", P(-L * .68 + i * .4, 0, high + 1.6 + i * 2.8), (long * .085 - i * .6, wide * (.45 - .03 * i), 1.35), turn); [w.box("glow_warm" if r.random() < .6 else "glass", P(-L * .68 + long * .085 - i * .15 + .12, wide * (.4 - .03 * i) * (-1 + k / 3.5), high + 1.9 + i * 2.8), (.1, .5, .45), turn) for k in range(8)]; [w.box("glow_warm" if r.random() < .5 else "glass", P(-L * .68 - long * .06 + k * long * .024, sg * (wide * (.45 - .03 * i) + .05), high + 1.9 + i * 2.8), (.4, .1, .4), turn) for k in range(6) for sg in (-1, 1)]
    w.rings("keel", P(-L * .8, 0, high + 9), P(-L * .82, 0, high + 17), [(0, wide * .16), (1, wide * .14)], 18); w.tube("cabin", P(L * .1, 0, high), P(L * .1, 0, high + 15), .3, 8); w.tube("cabin", P(L * .1, 0, high + 5), P(L * .42, 0, high + 13), .2, 6); w.light(P(L * .1, 0, high + 15.5), "white", .5); w.light(P(L * .97, 0, high + 3), "red", .4)
    for k in range(9): w.light(P(-L * .5 + k * L * .16, -wide * .5, high + 1.4), "sodium", .28)

if FIELD == 1: # Desert, stones, cactus, what is left of the mine, and the sea on one side.
    sea = lambda a: ease((math.cos(a - 2.6) - .25) * 2.4)
    def land(a, q): e = float(sea(a)); far_ = min(1, max(0, (q - 40) / 260)); return -.3 + (1 - e) * (2.2 * far_ + 5.5 * far_ * abs(bumps(a, q, 60)) + 26 * max(0, far_ - .25) * max(0, bumps(a, q, 210, 1) + .25)) - e * far_ * 9 + .5 * bumps(a, q, 14, 2)
    ground(land, 12, 620, "sand"); w.add("sea", [Vector((x, y, -1.6)) for x, y in ((-3000, -3000), (3000, -3000), (3000, 3000), (-3000, 3000))], [[0, 1, 2, 3]])
    for i in range(330): a, q = r.random() * math.tau, 27 + 190 * r.random() ** 1.6; e = r.random() ** 3; (float(sea(a)) < .8 or q < 60) and rough_rock(at(a, q, land(a, q)), .35 + e * (2.2 + q * .035), "rock")
    for i in range(26): a, q = i * math.tau / 26 + r.random() * .2, 32 + 16 * r.random(); b = 1.6 + 3.4 * r.random(); [rough_rock(at(a + r.uniform(-.09, .09), q + r.uniform(-3, 3), land(a, q) + k * b * .34), b * (1 - k * .22), "rock") for k in range(4)] if r.random() < .55 else None
    for i in range(150):
        a, q = r.random() * math.tau, 27 + 100 * r.random() ** 1.3; z = land(a, q) - .3
        if float(sea(a)) > .7: continue
        m = at(a, q, z); h = 3.2 + 4.5 * r.random(); w.rings("cactus", m, m + Vector((0, 0, h)), [(0, .26), (.05, .3), (.93, .27), (.98, .18), (1, .04)], 12)
        for k in range(r.randrange(2, 6)): b, z1 = r.random() * 6.3, h * (.25 + .35 * r.random()); o = Vector((math.cos(b), math.sin(b), 0)); p = m + Vector((0, 0, z1)); e = p + o * .85 + Vector((0, 0, .25)); w.tube("cactus", p, e, .2, 10); w.rings("cactus", e - Vector((0, 0, .1)), e + Vector((0, 0, h * (.35 + .4 * r.random()))), [(0, .2), (.94, .2), (1, .05)], 10)
    def ruin(a, q, wide, high, turn): # A wall with holes, broken off at the top.
        n = int(wide / 1.2); c, k = math.cos(turn), math.sin(turn); m = at(a, q, land(a, q) - 1)
        for i in range(n): h = high * (.55 + .45 * abs(math.sin(i * 1.7 + a * 9))) if i % 5 != 3 else high * .3; w.box("stone", m + Vector(((i - n / 2) * 1.2 * c, (i - n / 2) * 1.2 * k, h / 2)), (.62, .4, h / 2), turn); (i % 5 == 3) and w.box("stone", m + Vector(((i - n / 2) * 1.2 * c, (i - n / 2) * 1.2 * k, high * .8)), (.7, .4, high * .1), turn)
    for a, q, wide, high, turn in ((.5, 40, 20, 9, .2), (.62, 47, 16, 13, 1.4), (4.4, 44, 26, 10, 2.9), (4.62, 52, 14, 15, .4), (5.5, 70, 30, 12, 1), (1.5, 60, 24, 9, 2)): ruin(a, q, wide, high, turn)
    for a, q, h in ((.42, 46, 27), (4.5, 50, 31), (5.75, 95, 36)): m = at(a, q, land(a, q) - 1); w.rings("brick", m, m + Vector((0, 0, h)), [(0, 2.4), (.08, 2.3), (.081, 1.95), (.9, 1.35), (.905, 1.6), (.96, 1.7), (1, 1.6)], 28)
    for a, q in ((1.05, 58), (5.05, 80)): # The tower over the shaft, of beams.
        m = at(a, q, land(a, q) - 1); X = lambda x, y, z: m + Vector((x, y, z)); h = 21
        for x in (-1, 1):
            for y in (-1, 1): w.tube("beam", X(x * 4, y * 4, 0), X(x * 1.4, y * 1.4, h), .32, 7)
        for i in range(6): k = 4 - 2.6 * i / 6; g = 4 - 2.6 * (i + 1) / 6; z0, z1 = h * i / 6, h * (i + 1) / 6; [w.tube("beam", X(*p, z0), X(*t, z1), .16, 5) for p, t in (((-k, -k), (g, -g)), ((k, -k), (-g, -g)), ((-k, k), (g, g)), ((k, k), (-g, g)), ((-k, -k), (-g, g)), ((k, k), (g, -g)))]
        [w.tube("rust", X(0, 1.9 * math.cos(t * .449), h + 1.3 + 1.9 * math.sin(t * .449)), X(0, 1.9 * math.cos((t + 1) * .449), h + 1.3 + 1.9 * math.sin((t + 1) * .449)), .14, 6) for t in range(14)]; w.tube("beam", X(1, 1, h), X(17, 3, 0), .3, 7); w.tube("beam", X(1, -1, h), X(17, -3, 0), .3, 7)
if FIELD == 2: # The harbour: ships and cranes in the water, sheds and a town of lights.
    ground(lambda a, q: -.2, 12, 34, "quay", 4); w.add("water", [Vector((x, y, -2.2)) for x, y in ((-3000, -3000), (3000, -3000), (3000, 3000), (-3000, 3000))], [[0, 1, 2, 3]])
    for a, q, L, b, h, turn, col in ((.35, 62, 96, 15, 10, -.2, "hullgreen"), (1.75, 80, 120, 18, 13, 1.75, "hullred"), (3.3, 58, 84, 14, 9, 3.0, "hullblue"), (4.9, 95, 130, 19, 14, 1.2, "hullgreen"), (2.5, 190, 160, 22, 15, .4, "hullblue"), (5.9, 210, 170, 22, 16, 2.2, "hullred")): ship(at(a, q, -2.2), L, b, h, turn, col)
    for a, q, h, L, t, mat in ((.95, 48, 34, 30, 2.4, "craneyellow"), (1.25, 90, 40, 36, 3.8, "cranered"), (2.45, 50, 36, 32, .8, "cranered"), (2.95, 105, 42, 38, 5.2, "craneyellow"), (4.15, 46, 33, 28, 5.6, "craneyellow"), (4.45, 120, 44, 40, 1.0, "cranered"), (5.45, 54, 37, 33, 3.9, "cranered"), (5.8, 130, 44, 40, 4.6, "craneyellow"), (.05, 140, 46, 40, 2.9, "cranered")): crane(at(a, q, -.5), h, L, t, mat)
    for i in range(16): # Boxes stacked on the quay.
        a = r.random() * math.tau; m = at(a, 33 + r.random() * 6, 0); t = r.random() * 3
        for k in range(r.randrange(1, 5)): w.box(r.choice(("hullred", "hullblue", "hullgreen", "craneyellow")), m + Vector((r.uniform(-.2, .2), r.uniform(-.2, .2), 1.3 + 2.6 * k)), (6, 1.22, 1.3), t)
    for i in range(150): a = r.random() * math.tau; q = 300 + 260 * r.random(); h = 5 + 22 * r.random() ** 2; m = at(a, q, 0); w.box("dark", m + Vector((0, 0, h / 2)), (6 + 9 * r.random(), 6, h / 2), r.random()); [w.light(m + Vector((r.uniform(-10, 10), r.uniform(-10, 10), h * r.random() + .8)), r.choice(("sodium", "sodium", "white", "cyan", "red")), .8) for _ in range(5)]
    for i in range(34): a = i * math.tau / 34 + .05; m = at(a, 29.5, 0); w.tube("dark", m, m + Vector((0, 0, 8.6)), .09, 7); w.light(m + Vector((0, 0, 8.7)), "sodium", .22)
if FIELD == 3: # Other hotels, as empty as this one, palms, and the sea where the sun comes up.
    face = math.atan2(sun[0], sun[1]); sea = lambda a: float(ease((math.cos(a - face) - .1) * 2)); land = lambda a, q: -.2 + (1 - sea(a)) * (max(0, q - 60) * .035 + 2.4 * max(0, bumps(a, q, 60)) * min(1, q / 90)) - sea(a) * max(0, q - 40) * .05 + .2 * bumps(a, q, 9, 3)
    ground(land, 12, 600, "sand"); w.add("sea", [Vector((x, y, -1.4)) for x, y in ((-3000, -3000), (3000, -3000), (3000, 3000), (-3000, 3000))], [[0, 1, 2, 3]])
    def hotel(a, q, wide, deep, floors, turn, colour): # Floors and pillars; some of the walls are still there.
        c, k = math.cos(turn), math.sin(turn); m = at(a, q, land(a, q) - .5); P = lambda x, y, z: m + Vector((x * c - y * k, x * k + y * c, z)); step = 3.3; n = int(wide / 4.2)
        for f in range(floors + 1): gone = f > floors - 2; w.box("concrete", P(-wide * .12 if gone else 0, 0, f * step), (wide * (.36 if gone else .5), deep / 2, .16), turn)
        for f in range(floors):
            for i in range(n + 1):
                x = -wide / 2 + wide * i / n; [w.box("concrete", P(x, y, (f + .5) * step), (.2, .2, step / 2), turn) for y in (-deep / 2 + .3, deep / 2 - .3)]
                if i < n and r.random() < .5 and f < floors - 1: side = r.choice((-1, 1)); w.box(colour, P(x + wide / n / 2, side * (deep / 2 - .5), (f + .5) * step), (wide / n / 2 - .2, .1, step / 2 - .16), turn); r.random() < .6 and w.box("glass", P(x + wide / n / 2, side * (deep / 2 - .38), (f + .45) * step), (.9, .06, 1), turn)
                if i < n and r.random() < .7: w.box("concrete", P(x + wide / n / 2, r.choice((-1, 1)) * deep / 2, f * step + .55), (wide / n / 2, .06, .5), turn)
            w.box("inside", P(0, 0, (f + .5) * step), (wide * .46, .1, step / 2 - .1), turn)
        w.box(colour, P(wide / 2 + 2.2, 0, floors * step / 2 + 2), (2.2, deep * .35, floors * step / 2 + 2), turn)
        return P
    P = hotel(face + 2.2, 50, 46, 13, 9, -(face + 2.2) + .2, "pinkwall"); [w.box("glow_pink" if i % 3 else "dark", P(-14 + i * 3.1, -4, 32.5), (1.0, .15, 1.6), -(face + 2.2) + .2) for i in range(9)]
    hotel(face + 3.1, 66, 60, 14, 7, -(face + 3.1) - .3, "greenwall"); hotel(face + 3.9, 48, 34, 12, 12, -(face + 3.9) + .5, "yellowwall"); hotel(face + 1.45, 75, 40, 13, 6, -(face + 1.45), "greenwall"); hotel(face + 2.7, 120, 60, 16, 14, 1, "yellowwall"); hotel(face + 4.6, 105, 50, 15, 10, .4, "pinkwall")
    for i in range(80): a, q = r.random() * math.tau, 27 + 60 * r.random() ** 1.5; palm(at(a, q, land(a, q) - .3), 7 + 7 * r.random(), 1 + 3 * r.random(), "leaf" if r.random() < .75 else "deadleaf")
    for i in range(160): a, q = r.random() * math.tau, 27 + 90 * r.random(); rough_rock(at(a, q, land(a, q) - .1), .25 + 1.1 * r.random() ** 3, r.choice(("rock", "leafy")))
    for a in (face - 1.1, face + 1.0): # A board for guests who never came.
        m = at(a, 38, 0); t = -a; [w.tube("rust", m + Vector((x * math.cos(t), x * math.sin(t), 0)), m + Vector((x * math.cos(t), x * math.sin(t), 11)), .16, 7) for x in (-4, 0, 4)]; w.box("yellowwall", m + Vector((0, 0, 9)), (6, .12, 2.6), t)
if FIELD == 4: # The town goes on: gables behind gables, a church, palms and the masts of the harbour.
    ground(lambda a, q: max(0, q - 60) * .045, 12, 420, "street", 24)
    kinds = ("redwall", "yellowwall", "bluewall", "greenwall", "pinkwall")
    for ring, (q, n) in enumerate(((31, 23), (45, 31), (64, 40), (92, 52), (135, 66), (200, 80))):
        for i in range(n):
            a = (i + .5 * (ring % 2) + r.uniform(-.12, .12)) * math.tau / n; d = q + r.uniform(-2, 2) * (1 + ring * .3); wide = q * math.tau / n * r.uniform(.72, .96); high = r.choice((6, 7, 8.5, 9.5)) + ring * .6
            if ring == 0 and r.random() < .12: palm(at(a, d), 9 + 3 * r.random(), 1.5); continue
            house(at(a, d, max(0, d - 60) * .045), min(wide, 11), 7 + 2 * r.random(), high, -a, r.choice(kinds), .42 if ring < 3 else .3, r.random() < .72)
    for a, q, h in ((.7, 58, 25), (3.6, 90, 34)): # Towers.
        m = at(a, q); w.box("yellowwall", m + Vector((0, 0, h / 2)), (2.8, 2.8, h / 2), -a); w.box("trim", m + Vector((0, 0, h)), (3.3, 3.3, .35), -a); w.rings("trim", m + Vector((0, 0, h)), m + Vector((0, 0, h + 5)), [(0, 2.3), (.9, 2.3), (1, 2.6)], 16); w.rings("roof", m + Vector((0, 0, h + 5)), m + Vector((0, 0, h + 11)), [(0, 2.7), (.2, 2.6), (.42, 1.9), (.55, .9), (.6, .6), (1, .05)], 20); w.light(m + Vector((0, 0, h + 11.3)), "red", .3)
        [w.box("glow_warm", m + Vector((math.sin(-a + k * math.pi / 2) * -2.85, math.cos(-a + k * math.pi / 2) * 2.85, h * .84)), (.95, .95, .95), -a) for k in range(4)]
    for i in range(30): a, q = r.random() * math.tau, 28 + 40 * r.random(); palm(at(a, q), 9 + 6 * r.random(), 2.5 * r.random())
    for i in range(40): a = i * math.tau / 40; m = at(a, 28); w.tube("dark", m, m + Vector((0, 0, 6.8)), .07, 7); w.light(m + Vector((0, 0, 7)), r.choice(("warm", "warm", "sodium")), .24)
    for i in range(26): # Lamps on a string over the street.
        a, b = r.random() * math.tau, .25; p, q = at(a, 29, 7.4), at(a + b, 29, 7.4); [w.light(p + (q - p) * (k / 9) - Vector((0, 0, 1.2 * math.sin(math.pi * k / 9))), r.choice(("warm", "pink", "cyan", "green")), .11) for k in range(1, 9)]

COL = dict(sand=((.52, .33, .17), .95), rock=((.36, .22, .13), .9), cactus=((.12, .20, .07), .7), stone=((.50, .36, .22), .9), brick=((.40, .17, .09), .9), beam=((.20, .12, .07), .85), rust=((.30, .13, .06), .75), sea=((.010, .055, .075), .06), water=((.003, .007, .013), .05), quay=((.13, .13, .14), .7), dark=((.04, .045, .055), .7),
    hullgreen=((.05, .16, .11), .45), hullred=((.32, .045, .03), .45), hullblue=((.035, .08, .20), .45), keel=((.26, .04, .025), .6), cabin=((.62, .62, .58), .5), ship=((.55, .55, .5), .5), craneyellow=((.62, .33, .03), .5), cranered=((.5, .07, .03), .5), concrete=((.36, .31, .29), .9), inside=((.10, .08, .09), .9),
    pinkwall=((.62, .27, .27), .85), greenwall=((.24, .48, .42), .85), yellowwall=((.70, .44, .15), .85), redwall=((.48, .10, .07), .85), bluewall=((.07, .20, .42), .85), trim=((.72, .68, .60), .7), roof=((.34, .10, .06), .8), glass=((.02, .03, .045), .12), street=((.10, .085, .10), .7), leaf=((.055, .13, .035), .6), deadleaf=((.30, .19, .08), .8), leafy=((.10, .15, .05), .8), bark=((.20, .14, .09), .9))
GLOWS = dict(sodium=((1, .40, .07), 3.6), white=((.85, .93, 1), 3.4), cyan=((.15, .8, 1), 2.8), red=((1, .05, .03), 3), warm=((1, .55, .18), 1.9), pink=((1, .10, .55), 2.4), green=((.15, 1, .35), 2.2)); HAZE = np.clip(np.array(SKY[0]) * (1.0 if not NIGHT else .55), 0, 1) ** 2.2; REACH = {1: 520, 2: 420, 3: 260, 4: 330}[FIELD]
def material(name):
    m = bpy.data.materials.new(name); m.use_nodes = True; n, l = m.node_tree.nodes, m.node_tree.links; b = n["Principled BSDF"]; geo = n.new("ShaderNodeNewGeometry"); out = n["Material Output"]
    if name.startswith("glow_"): c, p = GLOWS[name[5:]]; b.inputs["Base Color"].default_value = (0, 0, 0, 1); b.inputs["Emission Color"].default_value = (*c, 1); b.inputs["Emission Strength"].default_value = p; m.cycles.emission_sampling = "NONE"
    else:
        c, rough = COL[name]; b.inputs["Roughness"].default_value = rough; t = n.new("ShaderNodeTexNoise"); t.inputs["Scale"].default_value = .55; t.inputs["Detail"].default_value = 9; t.inputs["Roughness"].default_value = .7; mp = n.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1, 1, 1 if name in ("sand", "rock", "sea", "water") else .25); l.new(geo.outputs["Position"], mp.inputs[0]); l.new(mp.outputs[0], t.inputs["Vector"])
        if name in ("sea", "water"):
            t.inputs["Scale"].default_value = .22; bu = n.new("ShaderNodeBump"); bu.inputs["Strength"].default_value = .55 if name == "sea" else .28; bu.inputs["Distance"].default_value = .8; l.new(t.outputs[0], bu.inputs["Height"]); l.new(bu.outputs[0], b.inputs["Normal"]); b.inputs["Base Color"].default_value = (*c, 1)
        else:
            mr = n.new("ShaderNodeMapRange"); l.new(t.outputs[0], mr.inputs[0]); mr.inputs[1].default_value = .3; mr.inputs[2].default_value = .72; mx = n.new("ShaderNodeMix"); mx.data_type = "RGBA"; l.new(mr.outputs[0], mx.inputs[0]); mx.inputs[6].default_value = (*[v * .55 for v in c], 1); mx.inputs[7].default_value = (*[min(1, v * 1.35) for v in c], 1); l.new(mx.outputs[2], b.inputs["Base Color"])
            if rough > .75: bu = n.new("ShaderNodeBump"); bu.inputs["Strength"].default_value = .7; bu.inputs["Distance"].default_value = .35; l.new(t.outputs[0], bu.inputs["Height"]); l.new(bu.outputs[0], b.inputs["Normal"])
    ln = n.new("ShaderNodeVectorMath"); ln.operation = "LENGTH"; l.new(geo.outputs["Position"], ln.inputs[0]); mr = n.new("ShaderNodeMapRange"); mr.interpolation_type = "SMOOTHSTEP"; l.new(ln.outputs["Value"], mr.inputs[0]); mr.inputs[1].default_value = 20; mr.inputs[2].default_value = REACH * 1.4; mr.inputs[4].default_value = .45 if name.startswith("glow_") else .93
    lp = n.new("ShaderNodeLightPath"); mu = n.new("ShaderNodeMath"); mu.operation = "MULTIPLY"; l.new(mr.outputs[0], mu.inputs[0]); l.new(lp.outputs["Is Camera Ray"], mu.inputs[1]); tr = n.new("ShaderNodeBsdfTransparent"); mx = n.new("ShaderNodeMixShader"); l.new(mu.outputs[0], mx.inputs[0]); l.new(b.outputs[0], mx.inputs[1]); l.new(tr.outputs[0], mx.inputs[2]); l.new(mx.outputs[0], out.inputs[0]) # Far away the haze of the sky takes its place.
    return m
for name, (v, f) in w.parts.items():
    me = bpy.data.meshes.new(name); me.from_pydata([tuple(p) for p in v], [], f); me.update(); o = bpy.data.objects.new(name, me); me.materials.append(material(name)); s.collection.objects.link(o)
    if name in ("sand", "bark", "cactus", "keel", "hullred", "hullblue", "hullgreen", "roof") or name.startswith("glow"): me.shade_smooth(); me.set_sharp_from_angle(angle=.6)
print("lamps", len(w.lights), "faces", sum(len(f) for v, f in w.parts.values()), flush=True)
lights = w.lights if len(w.lights) < 240 else sorted(w.lights, key=lambda q: q[0].length)[:150] + r.sample(w.lights, 90)
for i, (p, kind, size) in enumerate(lights): la = bpy.data.lights.new(f"p{i}", "POINT"); la.energy = (260 if NIGHT else 120) * (1 + p.length / 60) * (.5 if kind == "red" else 1); la.color = GLOWS[kind][0]; la.shadow_soft_size = .3; o = bpy.data.objects.new(f"p{i}", la); o.location = p + Vector((-p.x, -p.y, 0)).normalized() * (size + .4) + Vector((0, 0, -.3)); s.collection.objects.link(o)
k = max(1, W // 1024); small = sky[::k, ::k]; h, wd = small.shape[:2]; full = np.zeros((wd // 2, wd, 3), np.float32)
for i in range(wd // 2): a = np.pi / 2 - (i + .5) / (wd // 2) * np.pi; full[i] = small[int(np.clip((TOP - a) / (TOP - LOW) * h, 0, h - 1))] if a > -.02 else np.array(HAZE) * .2
full = np.roll(full, wd // 2, 1); im = bpy.data.images.new("sky", wd, wd // 2, float_buffer=True); im.pixels.foreach_set(np.concatenate([full[::-1], np.ones((*full.shape[:2], 1), np.float32)], -1).astype(np.float32).ravel()); im.update()
s.world = bpy.data.worlds.new("w"); s.world.use_nodes = True; n, l = s.world.node_tree.nodes, s.world.node_tree.links; env = n.new("ShaderNodeTexEnvironment"); env.image = im; tc = n.new("ShaderNodeTexCoord"); mp = n.new("ShaderNodeMapping"); mp.inputs["Rotation"].default_value[2] = -math.pi / 2
l.new(tc.outputs["Generated"], mp.inputs[0]); l.new(mp.outputs[0], env.inputs[0]); l.new(env.outputs[0], n["Background"].inputs[0]); n["Background"].inputs[1].default_value = 1.5
la = bpy.data.lights.new("sun", "SUN"); la.energy = 3.6 * light.max() * (.6 if NIGHT else 1); la.color = tuple((light / light.max()) ** 1.6); la.angle = .012; o = bpy.data.objects.new("sun", la); s.collection.objects.link(o); o.rotation_euler = Vector(sun).to_track_quat("Z", "Y").to_euler()
cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); s.collection.objects.link(co); s.camera = co; co.rotation_euler = (math.pi / 2, 0, 0); co.location = (0, 0, EYE); cam.type = "PANO"; cam.clip_end = 6000; p = cam if hasattr(cam, "panorama_type") else cam.cycles
p.panorama_type = "EQUIRECTANGULAR"; p.latitude_min, p.latitude_max, p.longitude_min, p.longitude_max = LOW, TOP, -math.pi, math.pi
part = .62; s.render.use_border = s.render.use_crop_to_border = True; s.render.border_min_x, s.render.border_max_x, s.render.border_min_y, s.render.border_max_y = 0, 1, 0, part
s.render.engine = "CYCLES"; c = s.cycles; c.device = "CPU"; c.samples = S; c.use_denoising = True; c.use_adaptive_sampling = True; c.adaptive_threshold = .03; c.max_bounces = 3; c.sample_clamp_indirect = 3; c.pixel_filter_type = "BLACKMAN_HARRIS"; c.filter_width = 1.2; c.transparent_max_bounces = 24
s.render.film_transparent = True; s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage = W, H, 100; s.render.image_settings.file_format = "OPEN_EXR"; s.render.image_settings.color_mode = "RGBA"; s.render.filepath = f"{OUT}/h{FIELD}.exr"; s.view_settings.view_transform = "Standard"
t = time.time(); bpy.ops.render.render(write_still=True); print("render", time.time() - t); q = bpy.data.images.load(s.render.filepath); rw, rh = q.size; a = np.empty(rw * rh * 4, np.float32); q.pixels.foreach_get(a); a = a.reshape(rh, rw, 4)[::-1]; a = np.roll(np.concatenate([np.zeros((H - rh, rw, 4), np.float32), a]), W // 2, 1)
# The mist lies where nothing is close: it takes the colour of the sky just above the horizon.
line = int((TOP - .02) / (TOP - LOW) * H); behind = sky.copy(); behind[line:] = sky[line - 1:line]
def bloom(a, rad): y = np.fft.fftfreq(H)[:, None]; x = np.fft.rfftfreq(W)[None]; k = np.exp(-2 * (math.pi * rad) ** 2 * (x * x + y * y)); return np.stack([np.clip(np.fft.irfft2(np.fft.rfft2(a[..., i]) * k, (H, W)), 0, None) for i in range(3)], -1)
full = behind * (1 - a[..., 3:]) + a[..., :3]; lamps = np.clip(a[..., :3] - 1.2, 0, 2.4); full = full + bloom(lamps, W / 1500) * (1.3 if NIGHT else .5) + bloom(lamps, W / 300) * (1.7 if NIGHT else .5)
np.save(f"{OUT}/sky{FIELD}.npy", sky)
def paper(c): c = c * 1.12; c = c * (1 + c * .12) / (1 + c * .55); c = np.clip(c, 0, 1) ** (1 / 2.2); g = c @ np.array([.3, .59, .11]); return np.clip(g[..., None] + (c - g[..., None]) * 1.18, 0, 1)
im = Image.fromarray((paper(full) * 255 + rng.random((H, W, 1)) * .9).clip(0, 255).astype("uint8")); im.save(f"{OUT}/sky{FIELD}.png"); im.save(f"{OUT}/sky{FIELD}.webp", quality=72, method=6); print(os.path.getsize(f"{OUT}/sky{FIELD}.webp") // 1000, "kB")
