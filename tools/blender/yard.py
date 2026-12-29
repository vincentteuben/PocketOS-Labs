"""The yard itself: floor, walls, containers, crates, machines, deck. Everything is built with real depth, lit by the sky,
   the sun and the lamps of the game, and what that gives is painted on the flat pieces of the game.
   yard.py bake <layout.json> <out.npy> <samples> [part of the full size]
   yard.py look <layout.json> <out.png> <samples> x y z yaw pitch
   In metres, as in the game: x right, y up, z ahead."""
import sys, math, json, time, random, os, tempfile
import bpy, numpy as np
from mathutils import Vector
from PIL import Image, ImageDraw, ImageFont
TMP = tempfile.mkdtemp(); MODE, LAYOUT, OUT, S = sys.argv[1], json.load(open(sys.argv[2])), sys.argv[3], int(sys.argv[4])
bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene
P = lambda v: (v[0], v[2], v[1]); r = random.Random(12); X = Vector((1, 0, 0)); Y = Vector((0, 1, 0)); Z = Vector((0, 0, 1))
FONT = "/usr/share/fonts/opentype/inter/InterDisplay-ExtraBold.otf"; FONT = FONT if os.path.exists(FONT) else "/usr/share/fonts/opentype/inter/Inter-ExtraBold.otf"

# -- Everything that is painted with a stencil, on one sheet; and one for the floor.
SHEET = 4096; ink = Image.new("RGBA", (SHEET, SHEET), (0, 0, 0, 0)); taken = [0, 0, 0]
def font(size): return ImageFont.truetype(FONT, size)
def stencil(im, text, box, fill, gaps=True):
    """Text that fills a box, cut as a stencil is: every letter hangs together with its plate."""
    x0, y0, x1, y1 = box; f = font(400); a, b, c, d = f.getbbox(text); m = Image.new("L", (c - a, d - b), 0); q = ImageDraw.Draw(m); q.text((-a, -b), text, 255, f)
    if gaps:
        for i, ch in enumerate(text):
            if ch not in "OQDBPRA0689": continue
            w0, w1 = f.getlength(text[:i]) - a, f.getlength(text[:i + 1]) - a; mid = (w0 + w1) / 2; q.rectangle((mid - 11, 0, mid + 11, d - b), fill=0)
    m = m.resize((max(1, int(x1 - x0)), max(1, int(y1 - y0))), Image.LANCZOS); im.paste(Image.new("RGBA", m.size, (*fill, 255)), (int(x0), int(y0)), m)
def decal(w, h, px, draw):
    """Room of w by h metres on the sheet; draw(image) gets a clean image of that size."""
    W, H = int(w * px), int(h * px)
    if taken[0] + W > SHEET: taken[0] = 0; taken[1] += taken[2] + 4; taken[2] = 0
    x, y = taken[0], taken[1]; assert y + H <= SHEET, "the sheet is full"; im = Image.new("RGBA", (W, H), (0, 0, 0, 0)); draw(im, ImageDraw.Draw(im), W, H, px); ink.paste(im, (x, y)); taken[0] += W + 4; taken[2] = max(taken[2], H)
    return x / SHEET, 1 - (y + H) / SHEET, W / SHEET, H / SHEET
CREAM, YELLOW, BLACK, RED = (236, 226, 208), (226, 160, 28), (26, 22, 26), (196, 44, 28)

# -- The builder: faces with a material, metres along them, a place on the stencil sheet, and a tint of their own.
V, F, M, UV, UD, TINT, NAMES = [], [], [], [], [], [], []
def quad(pts, n, mat, uv=None, ud=None, tint=.5):
    pts = [Vector(p) for p in pts]; uv = uv or [(0, 0)] * len(pts); ud = ud or [(-9, -9)] * len(pts)
    if (pts[1] - pts[0]).cross(pts[2] - pts[0]).dot(n) > 0: pts, uv, ud = pts[::-1], uv[::-1], ud[::-1]   # The mirror of P turns it round.
    if mat not in NAMES: NAMES.append(mat)
    o = len(V); V.extend(P(p) for p in pts); F.append(list(range(o, o + len(pts)))); M.append(NAMES.index(mat)); UV.extend(uv); UD.extend(ud); TINT.extend([tint] * len(pts))
class Side:
    """One side of a thing: u to the right, v up, d out of it."""
    def __init__(self, o, right, up, w, h): self.o, self.r, self.u, self.n, self.w, self.h = Vector(o), Vector(right), Vector(up), Vector(up).cross(Vector(right)), w, h; self.n = -self.n if False else self.n; self.stamp = None
    def at(self, u, v, d=0): return self.o + self.r * u + self.u * v + self.n * d
    def face(self, a, mat, tint=.5, turn=False):
        """a: corners (u, v, d)."""
        p = [self.at(*c) for c in a]; n = (p[1] - p[0]).cross(p[2] - p[0]); n = n if n.dot(self.n) > 0 or abs(n.dot(self.n)) < 1e-7 * 0 else -n; ud = None
        if self.stamp: x, y, w, h, u0, v0, uw, vh = self.stamp; ud = [(x + (c[0] - u0) / uw * w, y + (c[1] - v0) / vh * h) if -.01 <= (c[0] - u0) / uw <= 1.01 and -.01 <= (c[1] - v0) / vh <= 1.01 else None for c in a]; ud = ud if None not in ud else None
        quad(p, n, mat, [(c[1], c[0]) if turn else (c[0], c[1]) for c in a], ud, tint)
    def box(self, u0, u1, v0, v1, d0, d1, mat, tint=.5, grain=False, round=0):
        d1 = -.0015 if FIELD and abs(d1 + .004) < .002 else d1 # There the end of the next side lies.
        off = (r.random() * 9, r.random() * 9) if grain else (0, 0); turn = grain and v1 - v0 > u1 - u0; b = round; o = lambda u, v: ((v if turn else u) + off[0], (u if turn else v) + off[1])
        A = [(u0 + b, v0 + b), (u1 - b, v0 + b), (u1 - b, v1 - b), (u0 + b, v1 - b)]; B = [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]; keep = self.stamp; self.stamp = keep if not grain else None
        ud = None
        def put(c, n):
            q = None
            if self.stamp: x, y, w, h, us, vs, uw, vh = self.stamp; q = [(x + (k[0] - us) / uw * w, y + (k[1] - vs) / vh * h) for k in c]
            quad([self.at(*k) for k in c], n, mat, [o(k[0], k[1]) for k in c], q if q and all(self.stamp[0] - .001 <= a <= self.stamp[0] + self.stamp[2] + .001 and self.stamp[1] - .001 <= e <= self.stamp[1] + self.stamp[3] + .001 for a, e in q) else None, tint)
        put([(*k, d1) for k in A], self.n)
        for i in range(4):
            j = (i + 1) % 4; out = [-self.u, self.r, self.u, -self.r][i]
            if b: put([(*A[i], d1), (*A[j], d1), (*B[j], d1 - b), (*B[i], d1 - b)], out + self.n)
            C = [(min(max(u, .004), self.w - .004), min(max(v, .004), self.h - .004)) for u, v in (B[i], B[j])] # Never in the same plane as the next side.
            quad([self.at(*C[0], d1 - b), self.at(*C[1], d1 - b), self.at(*C[1], d0), self.at(*C[0], d0)], out, mat, [o(B[i][0], B[i][1] + d1), o(B[j][0], B[j][1] + d1), o(B[j][0], B[j][1] + d0), o(B[i][0], B[i][1] + d0)] if i % 2 == 0 else [o(B[i][0] + d1, B[i][1]), o(B[j][0] + d1, B[j][1]), o(B[j][0] + d0, B[j][1]), o(B[i][0] + d0, B[i][1])], None, tint)
        self.stamp = keep
    def tube(self, a, b, rad, mat, n=12, tint=.5, ends=True):
        a, b = self.at(*a), self.at(*b); w = (b - a); L = w.length; w = w / L; q = w.cross(self.n) if abs(w.dot(self.n)) < .9 else w.cross(self.u); q.normalize(); e = w.cross(q)
        c = [q * math.cos(i * math.tau / n) + e * math.sin(i * math.tau / n) for i in range(n)]
        for i in range(n): j = (i + 1) % n; quad([a + c[i] * rad, a + c[j] * rad, b + c[j] * rad, b + c[i] * rad], c[i] + c[j], mat, [(0, i * .1), (0, i * .1 + .1), (L, i * .1 + .1), (L, i * .1)], None, tint)
        if ends: quad([a + k * rad for k in c], -w, mat, None, None, tint); quad([b + k * rad for k in c], w, mat, None, None, tint)
    def disc(self, u, v, rad, d0, d1, mat, n=20, tint=.5): self.tube((u, v, d0), (u, v, d1), rad, mat, n, tint)
    def bolt(self, u, v, d, rad=.016, mat="worn"): self.tube((u, v, d - .004), (u, v, d + .012), rad, mat, 6)
    def ribs(self, u0, u1, v0, v1, d, deep, every, mat, upright=True, tint=.5):
        """Corrugated steel: flat, down, flat, up."""
        L = u1 - u0 if upright else v1 - v0; n = max(1, round(L / every)); e = L / n; line = []
        for i in range(n): line += [((i + a) * e, d - deep * b) for a, b in ((.0, 0), (.20, 0), (.34, 1), (.66, 1), (.80, 0))]
        line.append((L, d))
        for (a, da), (b, db) in zip(line, line[1:]):
            if b - a < 1e-6: continue
            self.face([(u0 + a, v0, da), (u0 + b, v0, db), (u0 + b, v1, db), (u0 + a, v1, da)] if upright else [(u0, v0 + a, da), (u1, v0 + a, da), (u1, v0 + b, db), (u0, v0 + b, db)], mat, tint)
def sides(lo, hi):
    """The four upright sides, then the top and the bottom."""
    d = hi - lo; h = d.y
    return [Side((lo.x, lo.y, lo.z), (1, 0, 0), Y, d.x, h), Side((hi.x, lo.y, hi.z), (-1, 0, 0), Y, d.x, h), Side((lo.x, lo.y, hi.z), (0, 0, -1), Y, d.z, h), Side((hi.x, lo.y, lo.z), (0, 0, 1), Y, d.z, h),
            Side((lo.x, hi.y, lo.z), (1, 0, 0), Z, d.x, d.z), Side((lo.x, lo.y, hi.z), (1, 0, 0), -Z, d.x, d.z)]
for q in sides(Vector((0, 0, 0)), Vector((1, 2, 3)))[:6]: assert (q.at(q.w / 2, q.h / 2, 0) - Vector((.5, 1, 1.5))).dot(q.n) > 0, "a side looks inward"
def core(lo, hi, deep, mat="dark"):
    lo, hi = lo + Vector((deep,) * 3), hi - Vector((deep,) * 3)
    for q in sides(lo, hi): q.face([(0, 0, 0), (q.w, 0, 0), (q.w, q.h, 0), (0, q.h, 0)], mat)

NAME = ["HELLYARD", "HANGMAN", "CRUDE OIL", "DANGER", "WRECKER", "EXPLOSIVE", "NO MERCY"]; count = [0]
def container(lo, hi, colour):
    core(lo, hi, .12); q = sides(lo, hi); paint = "paint_" + colour.lower(); tint = r.random(); i = count[0]; count[0] += 1; name = NAME[(i // 2 * 3 + i % 2 * 2) % len(NAME)]; along = 0 if hi.x - lo.x > hi.z - lo.z else 2
    number = f"HLYU {r.randrange(100, 999)} {r.randrange(100, 999)}"
    def side_ink(im, d, W, H, px):
        tall = .78 * px; f = font(400); a = f.getbbox(name); wide = min(W * .80, (a[2] - a[0]) / (a[3] - a[1]) * tall); stencil(im, name, ((W - wide) / 2, H * .30, (W + wide) / 2, H * .30 + tall), CREAM)
        stencil(im, number, (W - 1.75 * px, .20 * px, W - .25 * px, .38 * px), CREAM, False); stencil(im, "22G1", (W - .72 * px, .46 * px, W - .25 * px, .60 * px), CREAM, False)
        d.polygon([(.28 * px, H - .30 * px), (.52 * px, H - .74 * px), (.76 * px, H - .30 * px)], fill=(*YELLOW, 255), outline=(*BLACK, 255), width=int(.03 * px)); stencil(im, "!", (.49 * px, H - .60 * px, .55 * px, H - .36 * px), BLACK, False)
        stencil(im, "MAX GROSS 30480 KG", (W - 1.75 * px, H - .52 * px, W - .3 * px, H - .43 * px), CREAM, False); stencil(im, "TARE 2230 KG", (W - 1.75 * px, H - .38 * px, W - .8 * px, H - .29 * px), CREAM, False)
    def door_ink(im, d, W, H, px): stencil(im, number.replace(" ", ""), (W * .56, .30 * px, W * .92, .46 * px), CREAM, False); stencil(im, f"{i + 1:02d}", (W * .10, .30 * px, W * .30, .72 * px), CREAM); stencil(im, "NO SMOKING", (W * .10, H - .72 * px, W * .42, H - .6 * px), YELLOW, False)
    for k, a in enumerate(q[:4]):
        w, h = a.w, a.h; long = (k < 2) == (along == 0); x = decal(w, h, 118, side_ink if long else door_ink); a.stamp = (*x, 0, 0, w, h)
        for u in (0, w - .11): a.box(u, u + .11, 0, h, -.12, 0, paint, tint, round=.012)
        a.box(.11, w - .11, h - .10, h, -.12, 0, paint, tint, round=.012); a.box(.11, w - .11, 0, .14, -.12, 0, paint, tint, round=.012)
        for u in (0, w - .17):
            for v in (0, h - .13): a.box(u, u + .17, v, v + .13, -.1, .006, "casting", round=.010); a.disc(u + .085, v + .065, .034, -.02, .0075, "dark", 10)
        if long:
            a.ribs(.11, w - .11, .14, h - .10, -.012, .042, .27, paint, tint=tint)
            for u in (w * .25, w * .75): a.box(u - .17, u + .17, .03, .115, -.03, .001, "dark")
        else:
            mid = w / 2
            for u0, u1 in ((.115, mid - .006), (mid + .006, w - .115)):
                a.box(u0, u1, .145, h - .105, -.1, -.052, paint, tint)
                for v0, v1 in ((.22, .78), (.86, 1.42), (1.50, 2.06), (2.14, h - .16)): a.box(u0 + .09, u1 - .09, v0, v1, -.06, -.040, paint, tint, round=.012)
                for u in (u0 + .22, u1 - .22):
                    a.tube((u, .10, -.022), (u, h - .06, -.022), .019, "worn", 10)
                    for v in (.17, .8, 1.75, h - .15): a.box(u - .045, u + .045, v - .035, v + .035, -.055, -.004, "worn", round=.006)
                    a.box(u - .02, u + .26, 1.05, 1.10, -.030, -.006, "worn", round=.005); a.box(u + .16, u + .27, 1.0, 1.15, -.055, -.018, "casting", round=.005)
                for v in (.45, 1.1, 1.75, 2.3): e = u0 if u0 < mid - .2 else u1; a.box(e - .05 if e == u1 else e, e + .05 if e == u0 else e, v - .06, v + .06, -.055, -.008, "worn", round=.004)
            a.box(mid - .03, mid + .03, .15, h - .11, -.055, -.040, "rubber")
    t = q[4]; t.box(0, t.w, 0, .10, -.12, 0, paint, tint); t.box(0, t.w, t.h - .10, t.h, -.12, 0, paint, tint); t.box(0, .10, .10, t.h - .10, -.12, 0, paint, tint); t.box(t.w - .10, t.w, .10, t.h - .10, -.12, 0, paint, tint)
    t.ribs(.10, t.w - .10, .10, t.h - .10, -.008, .022, .30, paint, upright=along == 0, tint=tint)
    for u in (0, t.w - .17):
        for v in (0, t.h - .17): t.box(u, u + .17, v, v + .17, -.1, .006, "casting", round=.010); t.disc(u + .085, v + .085, .036, -.02, .0075, "dark", 10)
    b = q[5]; b.box(0, b.w, 0, b.h, -.12, 0, paint, tint)

def crate(lo, hi):
    core(lo, hi, .085); word = r.choice(("AMMO", "FRAGILE", "THIS WAY UP", "KEEP DRY", "TNT"))
    def crate_ink(im, d, W, H, px): stencil(im, word, (W * .22, H * .40, W * .78, H * .58), (30, 22, 18))
    x = decal(1, 1, 150, crate_ink)
    for k, a in enumerate(sides(lo, hi)):
        w, h = a.w, a.h; b = .125; n = max(3, round((h - .1) / .165)); e = h / n
        for i in range(n): a.box(.02, w - .02, i * e + .006, (i + 1) * e - .006, -.09, -.034 - .008 * r.random(), "wood", r.random(), True, .006)
        for v in (0, h - b): a.box(0, w, v, v + b, -.05, -.002, "wood", r.random(), True, .010)
        for u in (0, w - b): a.box(u, u + b, b + .003, h - b - .003, -.05, -.004, "wood", r.random(), True, .010)
        if k < 4: # A brace from corner to corner.
            p, q = Vector((b, b)), Vector((w - b, h - b)); q, p = (q, p) if r.random() < .5 else (Vector((w - b, b)), Vector((b, h - b))); t = (q - p).normalized(); o = Vector((-t.y, t.x)) * .058; L = (q - p).length; c = [(p + o * j + t * m) for j, m in ((-1, .03), (-1, L - .03), (1, L - .03), (1, .03))]; g = r.random() * 9
            quad([a.at(*k2, -.012) for k2 in c], a.n, "wood", [(g, 0), (g + L, 0), (g + L, .12), (g, .12)], None, r.random())
            for i in range(4): j = (i + 1) % 4; m = (c[i] + c[j]) / 2 - (p + q) / 2; quad([a.at(*c[i], -.012), a.at(*c[j], -.012), a.at(*c[j], -.045), a.at(*c[i], -.045)], a.r * m.x + a.u * m.y, "wood", [(g, 0), (g + 1, 0), (g + 1, .04), (g, .04)], None, .4)
        for u in (.045, w - .045):
            for v in (.035, .09, h - .035, h - .09): a.disc(u, v, .008, -.01, .001, "worn", 6)
        if k in (0, 3): a.stamp = (*x, 0, 0, w, h); a.face([(b, h * .36, -.0325), (w - b, h * .36, -.0325), (w - b, h * .62, -.0325), (b, h * .62, -.0325)], "plaque"); a.stamp = None

def block(lo, hi):
    core(lo, hi, .1, "concrete")
    for k, a in enumerate(sides(lo, hi)):
        w, h = a.w, a.h
        if k > 3: a.box(0, w, 0, h, -.1, 0, "concrete", round=.035); continue
        a.box(0, w, 0, .40, -.1, 0, "concrete", round=.03); a.box(0, w, .40, .80, -.1, -.008, "redwhite"); a.box(0, w, .80, h, -.1, 0, "concrete", round=.03)
        if w > 1:
            for u in (w * .2, w * .8): a.box(u - .14, u + .14, 0, .11, -.09, .0005, "dark")
            for u in (w * .1, w * .5, w * .9): a.bolt(u, .60, -.006, .026)

def machine(lo, hi):
    core(lo, hi, .13); q = sides(lo, hi)
    for a in q[4:]:
        a.box(0, a.w, 0, a.h, -.1, 0, "machine", round=.02)
    for a in q[:4]:
        nu = round(a.w / .85); e = a.w / nu; rows = [(0, .98), (.98, 1.98), (2.22, 3.18), (3.18, 4.2)]
        a.box(0, a.w, 1.98, 2.22, -.12, 0, "hazard", round=.01)
        for i in range(nu + 1): u = min(max(i * e, .035), a.w - .035); a.box(u - .035, u + .035, 0, a.h, -.12, -.001 if i in (0, nu) else -.010, "machine", .8, round=.008)
        for v in (0, .945, 3.15, 4.13): a.box(.035, a.w - .035, v, v + .07, -.12, -.006, "machine", .8, round=.008)
        for i in range(nu):
            for v0, v1 in rows:
                u0, u1, v0b, v1b = i * e + .04, (i + 1) * e - .04, v0 + .06, v1 - .05; w, h = u1 - u0, v1b - v0b; cu, cv = (u0 + u1) / 2, (v0b + v1b) / 2; k = r.random()
                a.box(u0, u1, v0b, v1b, -.13, -.085, "machine", r.random())
                if k < .24:
                    for j in range(9):
                        v = v0b + .06 + j * (h - .1) / 9; a.face([(u0 + .05, v, -.02), (u1 - .05, v, -.02), (u1 - .05, v + .075, -.082), (u0 + .05, v + .075, -.082)], "machine", .6); a.face([(u0 + .05, v - .008, -.02), (u1 - .05, v - .008, -.02), (u1 - .05, v, -.02), (u0 + .05, v, -.02)], "worn")
                elif k < .42:
                    big = r.random() < .5
                    for du, dv, R in (((0, 0, .30),) if big else ((-.19, .17, .15), (.19, .17, .15), (0, -.2, .17))):
                        a.disc(cu + du, cv + dv, R, -.09, -.030, "worn", 28); a.disc(cu + du, cv + dv, R * .88, -.09, -.0285, "dial", 28); t = r.random() * 4 + 5.2
                        for m in range(11): g = 3.9 - m * .47; c, z = math.cos(g), math.sin(g); a.tube((cu + du + c * R * .68, cv + dv + z * R * .68, -.028), (cu + du + c * R * .82, cv + dv + z * R * .82, -.028), R * .03, "black", 4)
                        a.tube((cu + du, cv + dv, -.026), (cu + du + math.cos(t) * R * .7, cv + dv + math.sin(t) * R * .7, -.026), R * .035, "redglow", 6); a.disc(cu + du, cv + dv, R * .1, -.03, -.020, "black", 10)
                elif k < .64:
                    for du, R, m in ((-.24, .062, "pipe"), (0, .072, "copper"), (.23, .055, "pipe")):
                        a.tube((cu + du, v0b, -.055), (cu + du, v1b, -.055), R, m, 18, r.random(), False)
                        for v in (v0b + .13, v1b - .13): a.tube((cu + du, v - .03, -.055), (cu + du, v + .03, -.055), R + .012, "casting", 18)
                    if r.random() < .6: v = cv; a.tube((cu, v, -.05), (cu, v, .012), .02, "worn", 8); a.tube((cu - .10, v, .008), (cu + .10, v, .008), .013, "redpaint", 8); a.tube((cu, v - .10, .008), (cu, v + .10, .008), .013, "redpaint", 8)
                elif k < .82:
                    a.box(u0 + .06, u1 - .06, cv - .02, v1b - .06, -.09, -.045, "casting", round=.012); a.box(u0 + .10, u1 - .10, cv + .02, v1b - .10, -.09, -.042, "screen")
                    for j in range(9): x = u0 + .14 + j * (w - .28) / 8; y = cv + .06 + (v1b - cv - .22) * (.5 + .45 * math.sin(j * 1.9 + i * 2)); a.box(x - .018, x + .018, cv + .05, y, -.05, -.0405, "trace")
                    for j in range(5): x = u0 + .13 + j * (w - .26) / 4; a.disc(x, cv - .14, .026, -.09, -.055, ("ledred", "ledgreen", "ledgreen", "ledamber", "casting")[(j * 3 + i) % 5], 10); a.box(x - .02, x + .02, cv - .30, cv - .22, -.09, -.05, "worn", round=.004)
                else:
                    a.box(u0 + .05, u1 - .05, v0b + .05, v1b - .05, -.09, -.05, "machine", r.random(), round=.012); a.disc(cu, cv, .27, -.09, -.045, "dark", 28)
                    for m in range(7): g = m * math.tau / 7; p = [(cu + math.cos(g + z) * R, cv + math.sin(g + z) * R, d) for z, R, d in ((0, .06, -.043), (0, .25, -.040), (.55, .25, -.044), (.5, .06, -.0445))]; a.face(p, "worn")
                    a.disc(cu, cv, .065, -.05, -.032, "casting", 14)
                    for m in range(4): a.tube((cu - .29, cv - .21 + m * .14, -.022), (cu + .29, cv - .21 + m * .14, -.022), .008, "worn", 6)
                    for x in (u0 + .09, u1 - .09):
                        for y in (v0b + .09, v1b - .09): a.bolt(x, y, -.048)

def pillar(lo, hi):
    core(lo, hi, .1, "concrete"); q = sides(lo, hi)
    for a in q[:4]:
        w, h = a.w, a.h; a.box(.1, w - .1, 0, h, -.1, -.035, "concrete", .3); a.box(.1, w - .1, .5, 1.1, -.1, -.030, "hazard")
        for u in (0, w - .115):
            a.box(u, u + .115, 0, h, -.1, 0, "steel", round=.008)
            for j in range(9): a.bolt(u + .057, .15 + j * .3, 0, .02)
        for v in (0, h - .16, 1.55): a.box(.115, w - .115, v, v + .16, -.1, -.006, "steel", round=.008)
    for a in q[4:]: a.box(0, a.w, 0, a.h, -.1, 0, "steel")

def deck(lo, hi):
    core(lo, hi, .1); q = sides(lo, hi)
    for a in q[:4]:
        a.box(0, a.w, 0, a.h, -.1, -.02, "hazard"); a.box(0, a.w, 0, .045, -.1, 0, "steel", round=.006); a.box(0, a.w, a.h - .045, a.h, -.1, 0, "steel", round=.006)
        for j in range(int(a.w / .75) + 1): a.bolt(min(a.w - .05, .05 + j * .75), a.h / 2, -.018, .024)
    t = q[4]; nu, nv = max(1, round(t.w / 1.5)), max(1, round(t.h / 1.5)); e, g = t.w / nu, t.h / nv
    for i in range(nu):
        for j in range(nv):
            t.box(i * e + .007, (i + 1) * e - .007, j * g + .007, (j + 1) * g - .007, -.05, -.004 * r.random(), "tread", r.random(), round=.006)
            for x in (.07, e - .07):
                for y in (.07, g - .07): t.bolt(i * e + x, j * g + y, -.004, .017)
    for u0, u1, v0, v1 in ((0, t.w, 0, .17), (0, t.w, t.h - .17, t.h), (0, .17, .17, t.h - .17), (t.w - .17, t.w, .17, t.h - .17)): t.box(u0, u1, v0, v1, -.05, .003, "hazard")
    b = q[5]; b.box(0, b.w, 0, b.h, -.1, -.07, "steel", .1)
    for i in range(int(b.w / 1.5) + 1): u = min(b.w - .07, max(.07, i * 1.5)); b.box(u - .07, u + .07, 0, b.h, -.1, 0, "steel", .4)
    for i in range(int(b.h / 1.5) + 1): v = min(b.h - .05, max(.05, i * 1.5)); b.box(0, b.w, v - .05, v + .05, -.1, -.02, "steel", .3)

def stair(lo, hi):
    core(lo, hi, .09); q = sides(lo, hi)
    for k, a in enumerate(q[:4]):
        if k < 2: # The step itself.
            a.box(0, a.w, 0, a.h, -.09, -.02, "steel", r.random()); a.box(0, a.w, a.h - .055, a.h, -.09, 0, "yellowpaint", round=.006)
            for j in range(int(a.w / .16)): a.disc(.13 + j * .16, a.h - .16, .035, -.03, -.0195, "dark", 10)
        else: a.box(0, a.w, 0, a.h, -.09, -.01, "steel", .5); a.box(0, a.w, a.h - .1, a.h, -.09, 0, "yellowpaint", round=.006)
    t = q[4]; t.box(0, t.w, .055, t.h - .055, -.05, 0, "tread", r.random()); t.box(0, t.w, 0, .055, -.05, .002, "yellowpaint"); t.box(0, t.w, t.h - .055, t.h, -.05, .002, "yellowpaint")

def rail(lo, hi):
    core(lo, hi, .085, "black"); q = sides(lo, hi)
    for a in q[:5]:
        w, h = a.w, a.h
        if w < .5 or h < .5: a.box(0, w, 0, h, -.08, 0, "yellowpaint", round=.02); continue
        a.box(0, w, h - .09, h, -.08, 0, "yellowpaint", round=.02); a.box(0, w, 0, .10, -.08, 0, "hazard"); a.box(0, w, .45, .50, -.08, -.012, "yellowpaint", round=.01)
        for i in range(3): u = min(w - .04, max(.04, i * w / 2)); a.box(u - .04, u + .04, 0, h, -.08, -.004, "yellowpaint", round=.01)
        n = int((w + h) / .085)
        for i in range(n):
            c = i * .085
            for sg in (0, 1):
                p, z = (max(0, c - h), min(c, h)), (min(c, w), max(0, c - w)); x = (lambda u: w - u) if sg else (lambda u: u)
                if z[0] - p[0] > .05: a.tube((x(p[0]), p[1], -.045 - .008 * sg), (x(z[0]), z[1], -.045 - .008 * sg), .007, "worn", 4, .5, False)

def wall(lo, hi):
    mid = (lo + hi) / 2; long = 0 if hi.x - lo.x > hi.z - lo.z else 2
    for k, a in enumerate(sides(lo, hi)):
        if k == 5: continue
        if k == 4: a.box(0, a.w, 0, a.h, -.1, 0, "concrete", .6); continue
        if a.w < 2 or a.n.dot(-mid) < 0: continue
        w, h = a.w, a.h; c = a.at(w / 2, 0); wrecker = c.x + c.z < 0; paint = "wall_blue" if wrecker else "wall_rust"; band = "yellowpaint" if wrecker else "whitepaint"; text = "NO MERCY" if wrecker else "OWN RISK"
        a.face([(0, 0, -.14), (w, 0, -.14), (w, h, -.14), (0, h, -.14)], "dark")
        a.box(0, w, 0, .82, -.13, 0, "concrete", round=.02); a.box(0, w, .82, 1.06, -.13, -.004, "hazard"); a.box(0, w, 1.06, 1.12, -.13, 0, "concrete", round=.012)
        x = decal(20, 2.6, 100, lambda im, d, W, H, px: stencil(im, text, (.2 * px, .1 * px, W - .2 * px, H - .1 * px), CREAM)); a.stamp = (*x, w / 2 - 10, 1.55, 20, 2.6); n = round((w - .3) / 4); e = w / n
        for i in range(n): a.ribs(i * e + .13, (i + 1) * e - .13, 1.12, 4.30, -.040, .055, .36, paint, tint=r.random()); a.stamp = None; a.ribs(i * e + .13, (i + 1) * e - .13, 4.30, 4.92, -.040, .055, .36, band); a.stamp = (*x, w / 2 - 10, 1.55, 20, 2.6)
        a.stamp = None; a.box(0, w, 4.92, h, -.13, 0, "steel", round=.02); a.box(0, w, 4.27, 4.33, -.1, -.03, "steel", round=.006)
        for i in range(n + 1):
            u = min(w - .13, max(.13, i * e)); a.box(u - .13, u + .13, 1.12, 4.92, -.13, -.022, "steel", .5, round=.01); a.box(u - .13, u - .10, 1.12, 4.92, -.03, 0, "steel", .7); a.box(u + .10, u + .13, 1.12, 4.92, -.03, 0, "steel", .7)
            for j in range(8): a.bolt(u - .05, 1.3 + j * .48, -.02, .02); a.bolt(u + .05, 1.3 + j * .48, -.02, .02)
        a.tube((0, 1.42, -.05), (w, 1.42, -.05), .038, "copper", 12); a.tube((0, 1.31, -.05), (w, 1.31, -.05), .024, "pipe", 10)
        for i in range(n):
            if r.random() < .55: # A sign on some of the panels.
                u, v = i * e + e * r.choice((.3, .7)), 1.72; kind = r.randrange(3)
                def sign(im, d, W, H, px):
                    d.rectangle((0, 0, W, H), fill=(*(YELLOW if kind == 0 else CREAM if kind == 1 else RED), 255)); d.rectangle((.02 * px, .02 * px, W - .02 * px, H - .02 * px), outline=(*(BLACK if kind < 2 else CREAM), 255), width=int(.015 * px)); c = BLACK if kind < 2 else CREAM
                    if kind == 0: d.polygon([(W * .5, H * .10), (W * .78, H * .58), (W * .22, H * .58)], fill=(*BLACK, 255)); stencil(im, "!", (W * .47, H * .24, W * .53, H * .53), YELLOW, False)
                    elif kind == 1: d.ellipse((W * .27, H * .08, W * .73, H * .60), outline=(*RED, 255), width=int(.05 * px)); d.line((W * .34, H * .17, W * .66, H * .52), fill=(*RED, 255), width=int(.05 * px))
                    else: stencil(im, "10 kV", (W * .14, H * .14, W * .86, H * .56), CREAM, False)
                    stencil(im, ("HOT PIPES", "NO FLAMES", "KEEP OFF")[kind], (W * .10, H * .70, W * .90, H * .88), c, False)
                y = decal(.75, .85, 150, sign); a.stamp = (*y, u - .375, v, .75, .85); a.box(u - .375, u + .375, v, v + .85, -.05, -.014, "sign"); a.stamp = None
                for du in (-.33, .33):
                    for dv in (.05, .80): a.bolt(u + du, v + dv, -.014, .014)

def floor(lo, hi):
    px = 72; W = int(46 * px); im = Image.new("RGBA", (W, W), (0, 0, 0, 0)); d = ImageDraw.Draw(im); at = lambda x, z: ((x + 23) * px, (23 - z) * px)
    def rect(x0, z0, x1, z1, c): a, b = at(min(x0, x1), max(z0, z1)); e, f = at(max(x0, x1), min(z0, z1)); d.rectangle((a, b, e, f), fill=(*c, 255))
    def hatch(x0, z0, x1, z1, every=.62): # Yellow stripes in a frame.
        a, b = at(x0, z1); e, f = at(x1, z0); t = Image.new("RGBA", (int(e - a), int(f - b)), (0, 0, 0, 0)); q = ImageDraw.Draw(t); k = every * px
        for i in range(-60, 120): q.polygon([(i * k, 0), (i * k + k * .5, 0), (i * k + k * .5 - t.size[1], t.size[1]), (i * k - t.size[1], t.size[1])], fill=(*YELLOW, 255))
        q.rectangle((0, 0, t.size[0] - 1, t.size[1] - 1), outline=(*YELLOW, 255), width=int(.09 * px)); im.paste(t, (int(a), int(b)))
    for sg in (-1, 1): # Around the deck, and before its stairs.
        for a, b in ((-5.7, -1.6), (1.6, 5.7)): rect(a, sg * 5.6 - .08, b, sg * 5.6 + .08, YELLOW)
        rect(sg * 5.6 - .08, -5.7, sg * 5.6 + .08, 5.7, YELLOW); hatch(-1.7, *sorted((sg * 10.05, sg * 11.05))[:1], 1.7, sorted((sg * 10.05, sg * 11.05))[1])
        for i in range(8): # Lanes from the corners.
            a, b = 7.2 + i * 1.45, 8.1 + i * 1.45; w = .07; d.polygon([at(sg * (a - w), sg * (a + w)), at(sg * (b - w), sg * (b + w)), at(sg * (b + w), sg * (b - w)), at(sg * (a + w), sg * (a - w))], fill=(*CREAM, 255))
    def word(text, x, z, w, h, turn, c=CREAM): t = Image.new("RGBA", (int(w * px), int(h * px)), (0, 0, 0, 0)); stencil(t, text, (0, 0, w * px, h * px), c); t = t.rotate(turn, expand=True); a, b = at(x, z); im.alpha_composite(t, (int(a - t.size[0] / 2), int(b - t.size[1] / 2)))
    word("WRECKER", -16.6, -14.05, 6.6, 1.5, 0); word("HANGMAN", 16.6, 14.05, 6.6, 1.5, 180); word("KEEP CLEAR", 0, -12.2, 3.6, .62, 0, YELLOW); word("KEEP CLEAR", 0, 12.2, 3.6, .62, 180, YELLOW); word("07", 16.5, -8.5, 2.4, 2.0, 0); word("12", -16.5, 8.5, 2.4, 2.0, 180)
    word("DANGER", -8.6, 7.4, 3.4, .8, 90); word("DANGER", 8.6, -7.4, 3.4, .8, -90)
    soot = Image.new("L", (W, W), 0); q = ImageDraw.Draw(soot) # Wheels, the dark joints of the slabs, and oil under the machines.
    for i in range(11):
        x, z, a = r.uniform(-19, 19), r.uniform(-19, 19), r.uniform(0, 6.28); bend = r.uniform(-.06, .06); p = [[], []]
        for k in range(60):
            for side in (0, 1): p[side].append(at(x + math.cos(a) * (.8 * side), z - math.sin(a) * (.8 * side)))
            x += math.sin(a) * .22; z += math.cos(a) * .22; a += bend * .5
        for side in p: q.line(side, fill=r.randrange(60, 130), width=int(.2 * px), joint="curve")
    joints = Image.new("L", (W, W), 0); j = ImageDraw.Draw(joints)
    for k in range(-5, 7): c = (k * 4 - 1 + 23) * px; j.line((c, 0, c, W), fill=255, width=4); j.line((0, W - c, W, W - c), fill=255, width=4)
    im.save(os.path.join(TMP, "floor_ink.png")); Image.merge("RGB", (soot, joints, soot)).save(os.path.join(TMP, "floor_soot.png"))
    t = Side((lo.x, 0, lo.z), (1, 0, 0), Z, 46, 46); u = lambda c: (c[0] / 46, c[1] / 46)
    n = 23
    for i in range(n):
        for k in range(n): c = [(i * 2, k * 2, 0), (i * 2 + 2, k * 2, 0), (i * 2 + 2, k * 2 + 2, 0), (i * 2, k * 2 + 2, 0)]; quad([t.at(*p) for p in c], Y, "floor", [p[:2] for p in c], [u(p) for p in c])
    for x, z in ((-8, -13.5), (8, 13.5), (-12, 2), (12, -2), (3.5, -8.2), (-3.5, 8.2), (18, -14), (-18, 14)): # Drains.
        g = Side((x - .5, 0, z - .32), (1, 0, 0), Z, 1, .64); g.box(0, 1, 0, .64, -.05, .003, "casting", round=.004)
        for i in range(11): g.box(.07 + i * .08, .115 + i * .08, .07, .57, -.02, .0045, "black")
    for x, z in ((-4, -18.6), (4, 18.6), (-20, -6), (20, 6)): g = Side((x, 0, z), (1, 0, 0), Z, 1, 1); g.disc(0, 0, .42, -.05, .003, "casting", 36); g.disc(0, 0, .35, -.05, .006, "steel", 36); [g.disc(math.cos(k * .785) * .22, math.sin(k * .785) * .22, .028, -.02, .0075, "black", 8) for k in range(8)]

MAKE = dict(Crate=crate, Block=block, Machine=machine, Pillar=pillar, Deck=deck, Stair=stair, Rail=rail, Wall=wall, Floor=floor)
lin = lambda h: tuple(((h >> k & 255) / 255) ** 2.2 for k in (16, 8, 0)); FIELD = LAYOUT.get("field", 0); MORE = {}
if FIELD: exec(compile(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "yards.py")).read(), "yards.py", "exec"))
for lo, hi, look in LAYOUT["solids"]:
    lo, hi = Vector(lo), Vector(hi); MAKE[look](lo, hi) if look in MAKE else container(lo, hi, look)

# -- Materials.
SKY = json.dumps(0); images = {}
def picture(path, colour=True):
    if path not in images: images[path] = bpy.data.images.load(path); images[path].colorspace_settings.name = "sRGB" if colour else "Non-Color"
    return images[path]
ink.save(os.path.join(TMP, "yard_ink.png")); N = 512 # The pattern of tread plate, as heights: ribs, each across the next.
y, x = np.mgrid[0:N, 0:N] / N * 2; cu, cv = np.floor(x), np.floor(y); fu, fv = x - cu - .5, y - cv - .5; t = np.where((cu + cv) % 2 == 1, 1, -1); a, b = (fu + fv * t) * .707, (fv - fu * t) * .707
Image.fromarray((np.clip(1.25 - np.maximum(np.abs(a) / .12, np.abs(b) / .40), 0, .25) * 4 * 255).astype("uint8")).save(os.path.join(TMP, "tread.png"))
def material(name):
    m = bpy.data.materials.new(name); m.use_nodes = True; n, l = m.node_tree.nodes, m.node_tree.links; b = n["Principled BSDF"]
    def link(v, k):
        if isinstance(v, tuple): k.default_value = (*v, 1) if len(v) == 3 and len(k.default_value) == 4 else v
        elif isinstance(v, (int, float)): k.default_value = v
        else: l.new(v, k)
    def mth(op, a, c=None): q = n.new("ShaderNodeMath"); q.operation = op; q.use_clamp = op in ("ADD", "SUBTRACT") and False; link(a, q.inputs[0]); c is not None and link(c, q.inputs[1]); return q.outputs[0]
    def mixc(t, a, c, how="MIX"): q = n.new("ShaderNodeMix"); q.data_type = "RGBA"; q.blend_type = how; link(t, q.inputs[0]); link(a, q.inputs[6]); link(c, q.inputs[7]); return q.outputs[2]
    def step(v, a, c): q = n.new("ShaderNodeMapRange"); q.interpolation_type = "SMOOTHSTEP"; link(v, q.inputs[0]); q.inputs[1].default_value = a; q.inputs[2].default_value = c; return q.outputs[0]
    geo = n.new("ShaderNodeNewGeometry"); pos = geo.outputs["Position"]; xyz = n.new("ShaderNodeSeparateXYZ"); l.new(pos, xyz.inputs[0]); high = xyz.outputs[2]
    um = n.new("ShaderNodeUVMap"); um.uv_map = "m"; ud = n.new("ShaderNodeUVMap"); ud.uv_map = "d"; at = n.new("ShaderNodeAttribute"); at.attribute_name = "tint"; tint = at.outputs["Fac"]; suv = n.new("ShaderNodeSeparateXYZ"); l.new(um.outputs[0], suv.inputs[0])
    def noise(scale, detail=6, rough=.6, stretch=(1, 1, 1), of=None): mp = n.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = stretch; l.new(of or pos, mp.inputs[0]); t = n.new("ShaderNodeTexNoise"); t.inputs["Scale"].default_value = scale; t.inputs["Detail"].default_value = detail; t.inputs["Roughness"].default_value = rough; l.new(mp.outputs[0], t.inputs["Vector"]); return t.outputs[0]
    def image(path, uv, colour=True, clip=True): t = n.new("ShaderNodeTexImage"); t.image = picture(path, colour); t.extension = "CLIP" if clip else "REPEAT"; l.new(uv, t.inputs[0]); return t
    def bump(h, strength, dist=.01, normal=None): q = n.new("ShaderNodeBump"); q.inputs["Strength"].default_value = strength; q.inputs["Distance"].default_value = dist; l.new(h, q.inputs["Height"]); normal and l.new(normal, q.inputs["Normal"]); return q.outputs[0]
    ao = n.new("ShaderNodeAmbientOcclusion"); ao.samples = 6; ao.inputs["Distance"].default_value = .10; corner = step(mth("SUBTRACT", 1, ao.outputs["AO"]), .25, .8)
    bv = n.new("ShaderNodeBevel"); bv.samples = 6; bv.inputs[0].default_value = .018; dt = n.new("ShaderNodeVectorMath"); dt.operation = "DOT_PRODUCT"; l.new(bv.outputs[0], dt.inputs[0]); l.new(geo.outputs["True Normal"], dt.inputs[1]); edge = step(mth("ADD", mth("SUBTRACT", 1, dt.outputs["Value"]), mth("MULTIPLY", mth("SUBTRACT", noise(22), .5), .22)), .02, .12)
    def finish(col, rough, metal=0, normal=None, dirt=.75):
        link(mixc(mth("MULTIPLY", corner, dirt), col, (.020, .013, .011)), b.inputs["Base Color"]); link(rough, b.inputs["Roughness"]); link(metal, b.inputs["Metallic"]); normal and l.new(normal, b.inputs["Normal"]); return m
    def rusty(col, much, rough=.45, metal=0., low=True, stamp=True, extra=None):
        """Paint with stencils on it, then rust: in spots, on edges, low down, and running from above."""
        if stamp: t = image(os.path.join(TMP, "yard_ink.png"), ud.outputs[0]); worn = mth("MULTIPLY", t.outputs[1], step(mth("ADD", noise(7, 8, .7), mth("MULTIPLY", noise(60, 2), .15)), .40, .50)); col = mixc(mth("MULTIPLY", worn, .93), col, t.outputs[0])
        fine = noise(34, 5, .7); rust = mixc(fine, lin(0x5a2810), lin(0xb0622c)); spots = noise(1.6, 9, .68); near = step(mth("SUBTRACT", 1.0, mth("MULTIPLY", mth("FRACT", mth("MULTIPLY", high, 1 / 2.6)) if low else high, 1.0)), .0, 1.0)
        k = mth("ADD", mth("ADD", spots, mth("MULTIPLY", near, .13)), much); a = step(k, .665, .72); run = mth("MULTIPLY", step(noise(5, 5, .6, (1, 1, .05)), .57, .72), .55)
        a = mth("MAXIMUM", a, mth("MULTIPLY", edge, step(noise(9), .38, .55))); col = mixc(run, col, mixc(.5, col, lin(0x43200f))); col = mixc(mth("MULTIPLY", step(noise(1.1, 6, .7, (1, 1, .35)), .42, .75), .42), col, (.045, .032, .028)); col = mixc(a, col, rust)
        return finish(col, mth("ADD", mth("MULTIPLY", a, .4), rough), mth("MULTIPLY", mth("SUBTRACT", 1, a), metal) if metal else 0, bump(mth("ADD", mth("MULTIPLY", a, mth("ADD", fine, .4)), mth("MULTIPLY", noise(8, 3), .4)), .35, .006, extra))
    def two(a, c, every, fifty=.5): q = mth("FRACT", mth("DIVIDE", mth("ADD", mth("ADD", suv.outputs[0], suv.outputs[1]), 50), every)); return mixc(step(q, fifty - .012, fifty + .012), a, c)
    vary = lambda c, much=.25: mixc(mth("ADD", mth("MULTIPLY", tint, .6), mth("MULTIPLY", noise(1.3, 4), .5)), tuple(v * (1 - much) for v in c), tuple(min(1, v * (1 + much)) for v in c))
    if name in MORE: return MORE[name](types.SimpleNamespace(**locals()))
    if name.startswith("paint_"): return rusty(vary(dict(red=lin(0xb02a1c), blue=lin(0x1c6296), yellow=lin(0xd28a14), green=lin(0x2f7446))[name[6:]]), .0)
    if name.startswith("wall_"): return rusty(vary(dict(blue=lin(0x2d6088), rust=lin(0x9a4622))[name[5:]]), .03, low=False)
    if name in ("yellowpaint", "whitepaint", "redpaint"): return rusty(vary(dict(yellowpaint=lin(0xe0a01c), whitepaint=lin(0xd8cfc2), redpaint=lin(0xc02818))[name], .15), .02, stamp=False)
    if name == "hazard": return rusty(two(lin(0xe6a41c), lin(0x1c181c), .42), .03, stamp=False)
    if name == "machine": return rusty(vary(lin(0x54697e), .3), .0, .38, .3, stamp=False)
    if name == "steel": return rusty(vary(lin(0x6e6c78), .3), .035, .42, .6, stamp=False)
    if name == "sign": t = image(os.path.join(TMP, "yard_ink.png"), ud.outputs[0]); return finish(mixc(step(noise(5, 8, .7), .62, .70), t.outputs[0], lin(0x7a4a2c)), .4, 0, bump(noise(4), .2, .01))
    if name == "plaque": t = image(os.path.join(TMP, "yard_ink.png"), ud.outputs[0]); tr = n.new("ShaderNodeBsdfTransparent"); mx = n.new("ShaderNodeMixShader"); b.inputs["Base Color"].default_value = (.018, .012, .010, 1); b.inputs["Roughness"].default_value = .8; link(mth("MULTIPLY", t.outputs[1], step(noise(14, 6), .36, .46)), mx.inputs[0]); l.new(tr.outputs[0], mx.inputs[1]); l.new(b.outputs[0], mx.inputs[2]); l.new(mx.outputs[0], n["Material Output"].inputs[0]); return m
    if name == "tread":
        mp = n.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1 / .22,) * 3; l.new(um.outputs[0], mp.inputs[0]); t = image(os.path.join(TMP, "tread.png"), mp.outputs[0], False, False); up = t.outputs[0]
        col = mixc(mth("MULTIPLY", up, .75), vary(lin(0x55535d), .3), lin(0xa8a4a8)); return rusty(col, .02, .36, .7, low=False, stamp=False, extra=bump(up, 1, .012))
    if name in ("worn", "casting", "pipe", "copper"): c = dict(worn=lin(0xa8a2a0), casting=lin(0x3c383e), pipe=lin(0x8c90a0), copper=lin(0xb26a3a))[name]; return finish(mixc(step(noise(6, 7, .7), .52, .66), mixc(edge, c, tuple(min(1, v * 1.8 + .05) for v in c)), lin(0x5e3218)), mth("ADD", .32, mth("MULTIPLY", noise(18), .25)), .8, bump(noise(40), .15, .004))
    if name in ("dark", "black", "rubber"): return finish((.022, .019, .023) if name == "dark" else (.010, .009, .011), .8)
    if name == "concrete":
        pit = step(noise(26, 3), .64, .70); col = mixc(noise(1.7, 8, .7), lin(0x665c5c), lin(0xb0a59e)); col = mixc(mth("MULTIPLY", step(noise(3, 5, .6, (1, 1, .08)), .5, .72), .6), col, lin(0x453c3c)); col = mixc(mth("MULTIPLY", step(mth("SUBTRACT", .45, high), 0, .5), .45), col, lin(0x40342e)); col = mixc(pit, col, lin(0x4a4242)); return finish(mixc(mth("MULTIPLY", edge, .5), col, lin(0xc4bab2)), .85, 0, bump(mth("SUBTRACT", noise(12, 8, .7), pit), .5, .012))
    if name == "redwhite": return finish(mixc(step(mth("ADD", noise(6, 9, .75), mth("MULTIPLY", edge, .2)), .57, .63), two(lin(0xc8301e), lin(0xe4dcd0), .62), lin(0x8e837e)), .6, 0, bump(noise(14, 8, .7), .4, .01))
    if name == "wood":
        a = noise(3.2, 6, .65, (1, 11, 1), um.outputs[0]); fine = noise(14, 3, .5, (1, 14, 1), um.outputs[0]); c = mixc(tint, lin(0x8a5a2c), lin(0xc68e4e)); c = mixc(step(a, .35, .68), mixc(.6, c, lin(0x4a2a14)), c); c = mixc(mth("MULTIPLY", step(fine, .52, .70), .55), c, lin(0x4e2e18)); c = mixc(mth("MULTIPLY", edge, .5), c, lin(0xd8ac70)); c = mixc(mth("MULTIPLY", step(noise(2.2, 6), .5, .75), .5), c, lin(0x5a4a40))
        return finish(c, .72, 0, bump(mth("ADD", a, fine), .4, .006), .9)
    if name == "floor":
        t = image(os.path.join(TMP, "floor_ink.png"), ud.outputs[0]); g = image(os.path.join(TMP, "floor_soot.png"), ud.outputs[0], False); ch = n.new("ShaderNodeSeparateColor"); l.new(g.outputs[0], ch.inputs[0]); soot, joint = ch.outputs[0], ch.outputs[1]
        big = noise(.22, 6, .6); mid = noise(1.6, 8, .7); fine = noise(18, 5, .7); stones = step(noise(15, 3), .60, .68)
        wv = n.new("ShaderNodeVectorMath"); wv.operation = "ADD"; q = n.new("ShaderNodeTexNoise"); q.inputs["Scale"].default_value = .9; q.inputs["Detail"].default_value = 6; l.new(pos, q.inputs[0]); w2 = n.new("ShaderNodeVectorMath"); w2.operation = "SCALE"; w2.inputs[3].default_value = 1.5; l.new(q.outputs[1], w2.inputs[0]); l.new(pos, wv.inputs[0]); l.new(w2.outputs[0], wv.inputs[1])
        vo = n.new("ShaderNodeTexVoronoi"); vo.feature = "DISTANCE_TO_EDGE"; vo.inputs["Scale"].default_value = .33; l.new(wv.outputs[0], vo.inputs["Vector"]); crack = mth("MULTIPLY", step(mth("SUBTRACT", .016, vo.outputs[0]), 0, .010), step(noise(.35, 3), .47, .55))
        col = mixc(step(big, .3, .7), lin(0x6a5f5f), lin(0x9c9089)); col = mixc(mth("MULTIPLY", step(mid, .35, .65), .70), col, lin(0x544a4c)); col = mixc(mth("MULTIPLY", stones, .45), col, lin(0xb6aaa0)); col = mixc(mth("MULTIPLY", mth("SUBTRACT", fine, .5), 1.4), col, (0, 0, 0))
        worn = step(mth("ADD", mth("MULTIPLY", noise(2.4, 9, .72), .75), mth("MULTIPLY", fine, .25)), .43, .53); col = mixc(mth("MULTIPLY", mth("MULTIPLY", t.outputs[1], worn), .88), col, mixc(.16, t.outputs[0], (.05, .04, .04)))
        col = mixc(mth("MULTIPLY", mth("MULTIPLY", soot, step(noise(3, 6), .30, .62)), 1.0), col, (.022, .018, .020)); oil = step(noise(.42, 7, .62), .635, .69); col = mixc(mth("MULTIPLY", oil, .85), col, (.020, .014, .020)); col = mixc(mth("MAXIMUM", mth("MULTIPLY", joint, .85), crack), col, (.014, .011, .012))
        wet = step(noise(.30, 4, .5, (1, 1, 1)), .625, .64) ; l.new(mixc(wet, (0, 0, 0), (.006, .012, .022) if FIELD else (.050, .021, .042)), b.inputs["Emission Color"]); b.inputs["Emission Strength"].default_value = 1.0; col = mixc(mth("MULTIPLY", wet, .8), col, (.012, .009, .014))
        h = mth("SUBTRACT", mth("ADD", mth("MULTIPLY", mid, .8), mth("MULTIPLY", fine, .35)), mth("MULTIPLY", mth("MAXIMUM", joint, crack), 1.6)); return finish(col, mth("SUBTRACT", .85, mth("MULTIPLY", mth("MAXIMUM", oil, wet), .6)), 0, bump(h, .55, .02))
    if name == "dial": b.inputs["Emission Color"].default_value = (1, .72, .38, 1); b.inputs["Emission Strength"].default_value = .10; return finish(lin(0xb8a888), .4, 0, None, .2)
    glow = dict(screen=((.02, .20, .17), 1), trace=((.12, 1, .75), 1.6), ledred=((1, .05, .02), 3), ledgreen=((.08, 1, .22), 2.2), ledamber=((1, .42, .05), 2.6), redglow=((.7, .03, .02), .5))[name]; b.inputs["Base Color"].default_value = (.02, .02, .02, 1); b.inputs["Emission Color"].default_value = (*glow[0], 1); b.inputs["Emission Strength"].default_value = glow[1]; return m

me = bpy.data.meshes.new("yard"); me.from_pydata(V, [], F); me.update()
for q, k in zip(me.polygons, M): q.material_index = k
for name, data in (("m", UV), ("d", UD)): me.uv_layers.new(name=name).data.foreach_set("uv", np.array(data, np.float32).ravel())
at = me.attributes.new("tint", "FLOAT", "CORNER"); at.data.foreach_set("value", np.array(TINT, np.float32))
yard = bpy.data.objects.new("yard", me); s.collection.objects.link(yard)
for k in NAMES: me.materials.append(material(k))
print("faces", len(F), "stencils to row", taken[1] + taken[2], flush=True)

# -- Light: the sky of the game, its sun and its lamps.
base = os.path.dirname(os.path.abspath(__file__)); sky = np.load(f"sky{FIELD or str()}.npy"); k = max(1, sky.shape[1] // 1024); sky = sky[::k, ::k]; h, wd = sky.shape[:2]; full = np.zeros((wd // 2, wd, 3), np.float32)
for i in range(wd // 2): a = np.pi / 2 - (i + .5) / (wd // 2) * np.pi; full[i] = sky[int(np.clip((1.45 - a) / 1.57 * h, 0, h - 1))] if a > -.02 else np.array([.05, .03, .04])
full = np.roll(full, wd // 2, 1); im = bpy.data.images.new("sky", wd, wd // 2, float_buffer=True); im.pixels.foreach_set(np.concatenate([full[::-1], np.ones((*full.shape[:2], 1), np.float32)], -1).astype(np.float32).ravel()); im.update()
s.world = bpy.data.worlds.new("w"); s.world.use_nodes = True; n, l = s.world.node_tree.nodes, s.world.node_tree.links; env = n.new("ShaderNodeTexEnvironment"); env.image = im; tc = n.new("ShaderNodeTexCoord"); mp = n.new("ShaderNodeMapping"); mp.inputs["Rotation"].default_value[2] = -math.pi / 2
l.new(tc.outputs["Generated"], mp.inputs[0]); l.new(mp.outputs[0], env.inputs[0]); l.new(env.outputs[0], n["Background"].inputs[0]); n["Background"].inputs[1].default_value = (2.1, 1.35, 3.2, 1.7, 3.2)[FIELD]
la = bpy.data.lights.new("sun", "SUN"); la.energy = (9.5, 9.5, 2.0, 8.0, 1.8)[FIELD]; la.color = (1, .52, .22) if not FIELD else tuple((v / max(LAYOUT["sun"][1])) ** 1.7 for v in LAYOUT["sun"][1]); la.angle = .012; o = bpy.data.objects.new("sun", la); s.collection.objects.link(o); o.rotation_euler = Vector(P(LAYOUT["sun"][0]) if FIELD else (-.72, .56, .46)).to_track_quat("Z", "Y").to_euler()
for at, light in LAYOUT["lamps"]:
    top = max(light); la = bpy.data.lights.new("lamp", "POINT"); la.energy = top * 17; la.color = tuple((v / top) ** 1.6 for v in light); la.shadow_soft_size = .12; o = bpy.data.objects.new("lamp", la); o.location = P(at); s.collection.objects.link(o)
s.render.engine = "CYCLES"; c = s.cycles; c.device = "CPU"; c.samples = S; c.use_denoising = True; c.max_bounces = 4; c.sample_clamp_indirect = 3; s.view_settings.view_transform = "Standard"
clock = time.time()
if MODE == "look":
    cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); s.collection.objects.link(co); s.camera = co; x, y, z, yaw, pitch = (float(v) for v in sys.argv[5:10]); way = Vector((math.sin(math.radians(yaw)) * math.cos(math.radians(pitch)), math.cos(math.radians(yaw)) * math.cos(math.radians(pitch)), math.sin(math.radians(pitch))))
    co.location = P((x, y, z)); co.rotation_euler = way.to_track_quat("-Z", "Y").to_euler(); cam.sensor_fit = "VERTICAL"; cam.sensor_height = 24; cam.lens = 24 * .72; s.render.resolution_x, s.render.resolution_y = 1000, 560; s.render.image_settings.file_format = "OPEN_EXR"; s.render.filepath = OUT + ".exr"
    bpy.ops.render.render(write_still=True); q = bpy.data.images.load(OUT + ".exr"); a = np.empty(1000 * 560 * 4, np.float32); q.pixels.foreach_get(a); sys.path.insert(0, base); sys.argv = ["x"]; from grade import paper
    Image.fromarray((paper(a.reshape(560, 1000, 4)[::-1][..., :3]) * 255).astype("uint8")).save(OUT); print("render", time.time() - clock); sys.exit()

part = float(sys.argv[5]) if len(sys.argv) > 5 else 1; W, H = LAYOUT["wide"], LAYOUT["high"]; v, f, uv = [], [], []
for corner, right, up, normal, left, top, wide, high in LAYOUT["pieces"]:
    C, R, U = Vector(corner), Vector(right), Vector(up); o = len(v); v += [P(C), P(C + R), P(C + R + U), P(C + U)]; q = [(left / W, 1 - (top + high) / H), ((left + wide) / W, 1 - (top + high) / H), ((left + wide) / W, 1 - top / H), (left / W, 1 - top / H)]; idx = [0, 1, 2, 3]
    a, b, d = (Vector(v[o + i]) for i in (0, 1, 2)); idx = idx if (b - a).cross(d - a).dot(Vector(P(normal))) > 0 else idx[::-1]; f.append([o + i for i in idx]); uv += [q[i] for i in idx]
lm = bpy.data.meshes.new("flat"); lm.from_pydata(v, [], f); lm.update(); lm.uv_layers.new(name="sheet").data.foreach_set("uv", np.array(uv, np.float32).ravel()); flat = bpy.data.objects.new("flat", lm); s.collection.objects.link(flat)
w, h = int(W * part), int(H * part); sheet = bpy.data.images.new("sheet", w, h, float_buffer=True, alpha=True); sheet.pixels.foreach_set(np.zeros(w * h * 4, np.float32)); sheet.update(); t = bpy.data.materials.new("bake"); t.use_nodes = True; q = t.node_tree.nodes.new("ShaderNodeTexImage"); q.image = sheet; t.node_tree.nodes.active = q; lm.materials.append(t)
for k in ("visible_camera", "visible_diffuse", "visible_glossy", "visible_transmission", "visible_shadow"): setattr(flat, k, False)
bk = s.render.bake; bk.use_selected_to_active = True; bk.cage_extrusion = .03; bk.max_ray_distance = .2; bk.margin = 0; bk.use_clear = False; bk.view_from = "ABOVE_SURFACE"
yard.select_set(True); flat.select_set(True); bpy.context.view_layer.objects.active = flat; bpy.ops.object.bake(type="COMBINED"); print("bake", time.time() - clock)
a = np.empty(w * h * 4, np.float32); sheet.pixels.foreach_get(a); np.save(OUT, a.reshape(h, w, 4)[::-1])
