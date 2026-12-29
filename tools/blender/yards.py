"""What the other four fields are made of; yard.py runs this in the middle of itself. FIELD: 1 GOLD MILL, 2 DRY DOCK, 3 DEAD HOTEL, 4 OLD TOWN.
   Every piece stays within ten centimetres of the flat side that the game draws."""
import types
MORE = {} # Materials of these fields: name -> what makes them, with the tools of material().
def dull(c, much=.25, rough=.88, size=2.2, edge=.35, bumpy=.5): # Stone, plaster and the like: spots, streaks from above, light edges.
    def make(q):
        col = q.mixc(q.step(q.noise(size, 8, .7), .3, .7), q.vary(tuple(v * .72 for v in lin(c)), much), q.vary(lin(c), much)); col = q.mixc(q.mth("MULTIPLY", q.step(q.noise(4, 5, .6, (1, 1, .07)), .52, .74), .5), col, tuple(v * .35 for v in lin(c)))
        col = q.mixc(q.mth("MULTIPLY", q.edge, edge), col, tuple(min(1, v * 1.7 + .05) for v in lin(c))); return q.finish(col, rough, 0, q.bump(q.mth("ADD", q.noise(9, 8, .7), q.mth("MULTIPLY", q.noise(40, 3), .4)), bumpy, .014))
    return make
def peeled(c, under=0x8a7a70, much=.10): # Old paint on plaster; where it fell off you see what it sat on. Stencils go over it.
    def make(q):
        t = q.image(os.path.join(TMP, "yard_ink.png"), q.ud.outputs[0]); base = q.vary(lin(c), much); base = q.mixc(q.mth("MULTIPLY", t.outputs[1], q.mth("MULTIPLY", q.step(q.noise(8, 8, .7), .36, .48), .92)), base, t.outputs[0]); base = q.mixc(q.mth("MULTIPLY", q.step(q.noise(3.5, 6, .6, (1, 1, .06)), .5, .75), .55), base, tuple(v * .4 for v in lin(c)))
        a = q.step(q.mth("ADD", q.noise(1.4, 9, .7), q.mth("MULTIPLY", q.edge, .12)), .585, .60); col = q.mixc(a, base, q.mixc(q.noise(6, 6, .7), tuple(v * .6 for v in lin(under)), lin(under))); return q.finish(col, .85, 0, q.bump(q.mth("SUBTRACT", q.mth("MULTIPLY", q.noise(14, 6), .3), a), .6, .012))
    return make
def painted(c, under=.0, rough=.45, metal=0.): return lambda q: q.rusty(q.vary(lin(c), .12), under, rough, metal)
def shine(c, power, gloss=.2): # Glass with light behind it.
    def make(q): q.b.inputs["Base Color"].default_value = (.02, .02, .02, 1); q.b.inputs["Roughness"].default_value = gloss; q.link(q.mixc(q.step(q.noise(2.2, 4), .3, .7), tuple(v * w for v, w in zip(c, (.62, .45, .35))), c), q.b.inputs["Emission Color"]); q.b.inputs["Emission Strength"].default_value = power; return q.m
    return make
def neon(q): # A stencil that shines; its colour is that of the sheet.
    t = q.image(os.path.join(TMP, "yard_ink.png"), q.ud.outputs[0]); q.b.inputs["Base Color"].default_value = (.018, .014, .022, 1); q.b.inputs["Roughness"].default_value = .5; q.link(q.mixc(t.outputs[1], (0, 0, 0), t.outputs[0]), q.b.inputs["Emission Color"]); q.b.inputs["Emission Strength"].default_value = 2.6; return q.m
def laid(wide, tall, one, two_, joint, gap=.03, shift=.5, wet=0., rough=.8, deep=.02): # Stones or tiles on the ground, or on a wall: from the picture, with real joints.
    def make(q):
        br = q.n.new("ShaderNodeTexBrick"); br.offset = shift; br.inputs["Scale"].default_value = 1; br.inputs["Brick Width"].default_value = wide; br.inputs["Row Height"].default_value = tall; br.inputs["Mortar Size"].default_value = gap; br.inputs["Mortar Smooth"].default_value = .4; br.inputs["Color1"].default_value = (*lin(one), 1); br.inputs["Color2"].default_value = (*lin(two_), 1); br.inputs["Mortar"].default_value = (*lin(joint), 1); q.l.new(q.um.outputs[0], br.inputs["Vector"])
        col = q.mixc(q.mth("MULTIPLY", q.step(q.noise(1.1, 8, .7), .38, .66), .6), br.outputs[0], tuple(v * .5 for v in lin(two_))); col = q.mixc(q.mth("MULTIPLY", q.step(q.noise(.35, 6, .65), .52, .66), .55), col, tuple(v * .8 for v in lin(joint)))
        v2 = q.n.new("ShaderNodeTexVoronoi"); v2.feature = "DISTANCE_TO_EDGE"; v2.inputs["Scale"].default_value = .4; q.l.new(q.pos, v2.inputs["Vector"]); crack = q.mth("MULTIPLY", q.step(q.mth("SUBTRACT", .012, v2.outputs[0]), 0, .008), q.step(q.noise(.4, 3), .5, .56)); col = q.mixc(crack, col, (.012, .01, .01))
        pool = q.step(q.noise(.33, 4, .5), .56, .62) if wet else 0.; col = q.mixc(q.mth("MULTIPLY", pool, .55), col, (.012, .012, .018)) if wet else col
        return q.finish(col, q.mth("SUBTRACT", rough, q.mth("MULTIPLY", pool, rough - .08)) if wet else rough, 0, q.bump(q.mth("SUBTRACT", q.mth("ADD", q.mth("MULTIPLY", q.noise(12, 6, .7), .35), q.mth("MULTIPLY", q.noise(1.6, 3), .3)), q.mth("ADD", br.outputs[1], crack)), .7, deep))
    return make
def sand(q): # Sand with stones in it; close to the mill the old pavement comes through.
    v2 = q.n.new("ShaderNodeTexVoronoi"); v2.feature = "DISTANCE_TO_EDGE"; v2.inputs["Scale"].default_value = 1.15; q.l.new(q.pos, v2.inputs["Vector"]); v3 = q.n.new("ShaderNodeTexVoronoi"); v3.inputs["Scale"].default_value = 1.15; q.l.new(q.pos, v3.inputs["Vector"]); ln = q.n.new("ShaderNodeVectorMath"); ln.operation = "LENGTH"; q.l.new(q.pos, ln.inputs[0])
    joint = q.step(v2.outputs[0], .02, .06); near = q.step(q.mth("ADD", q.mth("SUBTRACT", 1, q.mth("DIVIDE", ln.outputs["Value"], 17)), q.mth("MULTIPLY", q.mth("SUBTRACT", q.noise(.28, 5, .6), .5), 3.4)), .15, .32); stone = q.mth("MULTIPLY", joint, near)
    fine = q.noise(22, 5, .75); wave = q.noise(1.1, 4, .5, (1, 2.6, 1)); col = q.mixc(q.step(q.noise(.3, 6), .3, .7), lin(0xb98a58), lin(0xdcb27c)); col = q.mixc(q.mth("MULTIPLY", q.step(wave, .4, .62), .5), col, lin(0xa67848)); col = q.mixc(q.mth("MULTIPLY", q.step(q.noise(17, 3), .62, .68), .7), col, lin(0x7c6248)); bw = q.n.new("ShaderNodeSeparateColor"); q.l.new(v3.outputs[1], bw.inputs[0])
    slab = q.mixc(bw.outputs[0], lin(0x8e7a5e), lin(0xbca682)); slab = q.mixc(q.mth("MULTIPLY", q.step(q.noise(2.4, 8, .7), .4, .66), .55), slab, lin(0x6e5c46)); col = q.mixc(stone, col, slab); g = q.mth("ADD", q.mth("MULTIPLY", wave, .5), q.mth("MULTIPLY", fine, .3)); return q.finish(col, .95, 0, q.bump(q.mth("ADD", g, q.mth("MULTIPLY", stone, .9)), .75, .03))
MORE.update(stone=dull(0xc4a87c), stonedark=dull(0x9c8260), mortar=dull(0x7a6448, .1), brick=dull(0xa85836, .3), brickdark=dull(0x7a3c28, .3), beam=dull(0x6e4a2c, .3, .8), sand=sand, trim=dull(0xe6dccb, .06, .7), trimold=peeled(0xd8ccb8), concretewall=peeled(0x8f9498, 0x6e6a68, .06), pit=dull(0x2a2430, .1, .9),
    hull=painted(0x2c4260, .02), keel=painted(0x8c2a1c, .055), cabin=painted(0xd6d2c4, .0), girder=painted(0xdf9a1e, .02), glass=lambda q: q.finish((.015, .022, .035), .1, 0, None, .1), lit=shine((1, .56, .20), 1.9), litcold=shine((.55, .85, 1), 1.5), neon=neon, curtain=shine((.80, .20, .05), .9), fold=shine((.60, .12, .03), .6), bulb=shine((1, .7, .3), 5),
    pinkwall=peeled(0xd98f8c), mintwall=peeled(0x86b8a4), sandwall=peeled(0xd8b27a), oldred=peeled(0xb44a3a, 0xa08a78, .05), oldblue=peeled(0x3f74aa, 0x98a0a4, .05), oldyellow=peeled(0xdba440, 0xa89880, .05), oldgreen=peeled(0x4a9068, 0x909a88, .05), pinkhouse=peeled(0xd07a80, 0xa08a80, .05), shutter=painted(0x2c6a54, .0, .6), shutterred=painted(0x8c2f24, .0, .6), door=dull(0x5a3422, .3, .6),
    pool=laid(.30, .30, 0x69b4b4, 0x86c8c2, 0x39686a, .022, 0), terrace=laid(1, 1, 0xc99a7a, 0xe0c6a4, 0x54443a, .03, 0), cobble=laid(.36, .22, 0x5e5a68, 0x86808a, 0x201d26, .045, .5, 1, .55, .035), roofdeck=laid(1.4, .7, 0x6a6266, 0x544e54, 0x2c282e, .02), clay=laid(.32, .42, 0xb0563a, 0x8a3e2a, 0x3a1c16, .045), vend=painted(0xb8201c, .0, .35), can=painted(0xd8d4cc, .0, .3), rebar=dull(0x6a3a22, .2, .8))

def plain_core(lo, hi, deep=.1, mat="mortar"): core(lo, hi, deep, mat)
def text(w, h, px, words, colour, gaps=True): return decal(w, h, px, lambda im, d, W, H, k: stencil(im, words, (W * .03, H * .08, W * .97, H * .92), colour, gaps))
PINK, CYAN, LIME, AMBER, HOT = (255, 60, 170), (70, 220, 255), (90, 255, 120), (255, 170, 50), (255, 60, 40)
def neon_sign(a, u0, u1, v0, v1, words, colour, frame=True):
    """A dark board with letters that shine, and a line of light around it."""
    w, h = u1 - u0, v1 - v0
    def draw(im, d, W, H, k):
        frame and d.rounded_rectangle((W * .02 + 2, H * .05 + 2, W * .98 - 2, H * .95 - 2), radius=int(.08 * k), outline=(*colour, 255), width=max(3, int(.035 * k))); tall = h > w * 1.4
        if not tall: stencil(im, words, (W * .09, H * .20, W * .91, H * .80), colour, False); return
        n = len(words)
        for i, ch in enumerate(words): stencil(im, ch, (W * .22, H * (.05 + .9 * (i + .12) / n), W * .78, H * (.05 + .9 * (i + .88) / n)), colour, False)
    x = decal(w, h, 110, draw); a.box(u0, u1, v0, v1, -.08, .006, "pit", round=.01); a.stamp = (*x, u0, v0, w, h); a.face([(u0, v0, .009), (u1, v0, .009), (u1, v1, .009), (u0, v1, .009)], "neon"); a.stamp = None
def without(b, h):
    """What is left of place b when h is cut out of it."""
    u0, u1, v0, v1 = b; a0, a1, c0, c1 = max(u0, h[0]), min(u1, h[1]), max(v0, h[2]), min(v1, h[3])
    if a1 - a0 < .01 or c1 - c0 < .01: return [b]
    return [q for q in ((u0, a0, v0, v1), (a1, u1, v0, v1), (a0, a1, v0, c0), (a0, a1, c1, v1)) if q[1] - q[0] > .015 and q[3] - q[2] > .015]
def masonry(a, u0, u1, v0, v1, mat, long, tall, deep=.055, joint=.012, holes=()):
    """Stones in rows, none like the other. holes: places to leave open, as (u0, u1, v0, v1)."""
    n = max(1, round((v1 - v0) / tall)); e = (v1 - v0) / n
    for i in range(n):
        u = u0; v = v0 + i * e; first = True
        while u < u1 - .02:
            g = long * r.uniform(.6, 1.4) * (.5 if first and i % 2 else 1); first = False; x = u1 if u + g > u1 - long * .35 else u + g
            left = [(u + joint * .5, x - joint * .5, v + joint * .5, v + e - joint * .5)]
            for h in holes: left = [c for b in left for c in without(b, h)]
            z, t = -.006 - deep * r.random() ** 1.5, r.random(); [a.box(*b, -.1, z, mat, t, round=min(.022 if tall > .25 else .010, (b[1] - b[0]) * .3, (b[3] - b[2]) * .3)) for b in left]; u = x
def window(a, u, v, w, h, frame="trim", inside="glass", shutters=None, sill=True, cross=True, z=-.018):
    """Around (u, v), its lower middle."""
    a.box(u - w / 2 - .09, u - w / 2, v - .04, v + h + .10, -.09, .0, frame, round=.012); a.box(u + w / 2, u + w / 2 + .09, v - .04, v + h + .10, -.09, .0, frame, round=.012); a.box(u - w / 2, u + w / 2, v + h, v + h + .10, -.09, .0, frame, round=.012); a.box(u - w / 2, u + w / 2, v - .04, v + .03, -.09, .0, frame, round=.008)
    a.face([(u - w / 2, v, z), (u + w / 2, v, z), (u + w / 2, v + h, z), (u - w / 2, v + h, z)], inside, r.random())
    if inside == "lit" and r.random() < .75: # Curtains, and now and then somebody behind them.
        e = w * r.uniform(.14, .30); f = lambda x0, x1, y0, y1, m2, d: a.face([(x0, y0, z + d), (x1, y0, z + d), (x1, y1, z + d), (x0, y1, z + d)], m2, r.random()); [f(u + s2 * (w / 2 - e * j / 4) - e / 8, u + s2 * (w / 2 - e * j / 4) + e / 8, v, v + h, "curtain" if j % 2 else "fold", .002) for s2 in (-1, 1) for j in range(1, 4)]; f(u - w / 2, u + w / 2, v + h * .88, v + h, "curtain", .003)
        if r.random() < .35: c, g = u + r.uniform(-.12, .12) * w, min(w * .2, h * .16); a.disc(c, v + h * .56, g * .62, z - .01, z + .001, "pit", 18); a.face([(c - g * 1.15, v, z + .001), (c + g * 1.15, v, z + .001), (c + g * 1.05, v + h * .34, z + .001), (c + g * .5, v + h * .43, z + .001), (c - g * .5, v + h * .43, z + .001), (c - g * 1.05, v + h * .34, z + .001)], "pit")
    if cross: a.box(u - .022, u + .022, v + .03, v + h, -.08, z + .010, frame); [a.box(u - w / 2, u + w / 2, v + h * k - .02, v + h * k + .02, -.08, z + .009, frame) for k in (.36, .68)]
    if shutters:
        for sg in (-1, 1):
            c = u + sg * (w / 2 + .09 + w * .27); a.box(c - w * .25, c + w * .25, v - .02, v + h + .04, -.09, -.012, shutters, r.random(), round=.008)
            for j in range(int(h / .11)): a.box(c - w * .20, c + w * .20, v + .06 + j * .11, v + .12 + j * .11, -.05, -.002, shutters, r.random(), round=.008)
def doorway(a, u, w, h, frame="trim", leaf="door", light=None):
    a.box(u - w / 2 - .12, u - w / 2, 0, h + .12, -.09, 0, frame, round=.012); a.box(u + w / 2, u + w / 2 + .12, 0, h + .12, -.09, 0, frame, round=.012); a.box(u - w / 2, u + w / 2, h, h + .12, -.09, 0, frame, round=.012); a.box(u - w / 2, u + w / 2, 0, h, -.12, -.018, leaf, r.random())
    if light: a.face([(u - w * .32, h * .5, -.012), (u + w * .32, h * .5, -.012), (u + w * .32, h * .92, -.012), (u - w * .32, h * .92, -.012)], light)
    else: [a.box(u + x - w * .17, u + x + w * .17, h * y0, h * y1, -.07, -.008, leaf, r.random(), round=.012) for x in (-w * .22, w * .22) for y0, y1 in ((.08, .42), (.50, .92))]
    a.disc(u + w * .40, h * .47, .035, -.07, -.002, "worn", 10)
def spread(w, each): n = max(1, round(w / each)); return [(i + .5) * w / n for i in range(n)]
def inward(a, lo, hi): return a.w > 2 and a.n.dot(-(lo + hi) / 2) > 0

# -- GOLD MILL.
def mill_stone(lo, hi, mat="stone", dark="stonedark", long=.62, tall=.36):
    plain_core(lo, hi, .1); q = sides(lo, hi)
    for a in q[:4]:
        w, h = a.w, a.h; holes = []
        if mat == "stone" and h > 2.4 and w > 2.2: # Small windows with a stone arch, and some of them walled up.
            for u in spread(w, 2.6):
                if r.random() < .6 and w > 2.4: v = min(h - 1.35, 1.35); holes.append((u - .42, u + .42, v, v + .95)); a.box(u - .42, u + .42, v, v + .95, -.12, -.095, "pit"); [a.box(u - .60, u - .42, v + i * .32, v + .30 + i * .32, -.1, .0, dark, r.random(), round=.02) for i in range(3)]; [a.box(u + .42, u + .60, v + i * .32, v + .30 + i * .32, -.1, .0, dark, r.random(), round=.02) for i in range(3)]; a.box(u - .62, u + .62, v + .95, v + 1.19, -.1, .0, dark, r.random(), round=.02); a.box(u - .5, u + .5, v - .10, v, -.1, .0, dark, r.random(), round=.015); r.random() < .4 and masonry(a, u - .42, u + .42, v, v + .95, "brick", .4, .16, .02)
        masonry(a, 0, w, 0, h, mat, long, tall, holes=holes)
    for a in q[4:]: masonry(a, 0, a.w, 0, a.h, mat if mat == "brick" else dark, long * 1.2, tall * 1.6, .03)
def mill_brick(lo, hi):
    if hi.y - lo.y < 6: return mill_stone(lo, hi, "brick", "brickdark", .42, .17)
    plain_core(lo, hi, .1); q = sides(lo, hi) # The chimney.
    for a in q[:4]:
        masonry(a, 0, a.w, 0, a.h - .75, "brick", .42, .17); [a.box(0, a.w, a.h - .75 + i * .25, a.h - .52 + i * .25, -.1, -.045 + i * .022, "brickdark", r.random(), round=.015) for i in range(3)]; [a.box(-.0, a.w, v, v + .09, -.1, .0, "worn", round=.01) for v in (2.4, 4.6, 6.6)]
        for j in range(3): x = text(1.2, .95, 90, ("G", "M", "Co")[j], (110, 34, 22)); a.stamp = (*x, a.w / 2 - .6, 5.45 - j * 1.25, 1.2, .95); a.box(a.w / 2 - .6, a.w / 2 + .6, 5.45 - j * 1.25, 6.4 - j * 1.25, -.09, .004, "trimold"); a.stamp = None
    mill_top(q[4])
def mill_top(a): masonry(a, 0, a.w, 0, a.h, "stonedark", .8, .6, .03)
def mill_wall(lo, hi):
    for k, a in enumerate(sides(lo, hi)):
        if k == 5: continue
        if k == 4: mill_top(a); continue
        if not inward(a, lo, hi): continue
        w, h = a.w, a.h; a.face([(0, 0, -.12), (w, 0, -.12), (w, h, -.12), (0, h, -.12)], "mortar"); holes = []; n = round(w / 5.5); e = w / n
        for i in range(n + 1): # Buttresses, and between them a niche, a gate of planks or old letters.
            u = min(w - .35, max(.35, i * e)); holes.append((u - .35, u + .35, 0, h)); [a.box(u - .35 + (j % 2) * .04, u + .35 - (j % 2) * .04, j * .4, j * .4 + .385, -.1, .0, "stonedark", r.random(), round=.025) for j in range(13)]
        for i in range(n):
            u = (i + .5) * e; kind = i % 3
            if kind == 0:
                x0, x1, top = u - 1.1, u + 1.1, 2.5; holes += [(x0 - .27, x1 + .27, 0, top + .1), (x0, x1, 0, top + 1.0)]; a.box(x0, x1, 0, top + 1, -.13, -.10, "pit"); [a.box(x0 + j * .1, x0 + j * .1 + .1, top + .95 * math.sqrt(max(0, 1 - ((j + .5) / 11 - 1) ** 2)), top + 1.02, -.12, -.012, "stone", .5) for j in range(22)]
                for j in range(8): a.box(x0 - .28, x0, j * .32, j * .32 + .305, -.1, .0, "stonedark", r.random(), round=.02); a.box(x1, x1 + .28, j * .32, j * .32 + .305, -.1, .0, "stonedark", r.random(), round=.02)
                for j in range(9): # The arch.
                    g0, g1 = math.pi * j / 9 + .02, math.pi * (j + 1) / 9 - .02; c = [(u + math.cos(g) * R, top + math.sin(g) * R * .85, 0) for g, R in ((g0, 1.1), (g0, 1.4), (g1, 1.4), (g1, 1.1))]; a.face(c, "stonedark", r.random()); [a.face([c[m2], c[(m2 + 1) % 4], (*c[(m2 + 1) % 4][:2], -.1), (*c[m2][:2], -.1)], "stonedark", .4) for m2 in range(4)]
                for j in range(11): y = r.uniform(-.02, .0); a.box(x0 + j * .2 + .008, x0 + j * .2 + .192, .02, top + .1 + .8 * math.sqrt(max(0, 1 - ((j + .5) * .2 - 1.1) ** 2 / 1.21)), -.12, -.055 + y, "wood", r.random() * .5, True, .006)
                [a.box(x0, x1, v, v + .16, -.08, -.035, "beam", r.random(), round=.01) for v in (.5, 1.9)]; [a.bolt(x0 + .1 + j * .2, v + .08, -.034, .018) for v in (.5, 1.9) for j in range(11)]
            elif kind == 1:
                for du in (-.95, .95): holes.append((u + du - .55, u + du + .55, 1.5, 3.1)); a.box(u + du - .38, u + du + .38, 1.68, 2.85, -.13, -.10, "pit"); a.box(u + du - .55, u + du - .38, 1.5, 3.1, -.1, 0, "stonedark", r.random(), round=.02); a.box(u + du + .38, u + du + .55, 1.5, 3.1, -.1, 0, "stonedark", r.random(), round=.02); a.box(u + du - .38, u + du + .38, 2.85, 3.1, -.1, 0, "stonedark", r.random(), round=.02); a.box(u + du - .38, u + du + .38, 1.5, 1.68, -.1, 0, "stonedark", r.random(), round=.02); [a.tube((u + du + x, 1.68, -.05), (u + du + x, 2.85, -.05), .02, "worn", 8) for x in (-.2, 0, .2)]
            else:
                holes.append((u - 1.75, u + 1.75, 1.7, 3.5)); x = text(3.5, 1.8, 90, ("GOLD MILL", "KEEP OUT", "NO LAW", "DEAD END")[(i // 3 + k) % 4], (120, 52, 34)); a.stamp = (*x, u - 1.75, 1.7, 3.5, 1.8); a.box(u - 1.75, u + 1.75, 1.7, 3.5, -.1, -.02, "trimold", round=.02); a.stamp = None
        masonry(a, 0, w, 0, h - .22, "stone", .62, .36, holes=holes); u = 0
        while u < w - .1: x = min(w, u + r.uniform(.7, 1.2)); a.box(u + .01, x - .01, h - .22, h, -.1, 0, "stonedark", r.random(), round=.03); u = x
def mill_engine(lo, hi):
    core(lo, hi, .1); q = sides(lo, hi)
    for a in q[:4]:
        w, h = a.w, a.h; [a.box(u0, u1, 0, h, -.1, 0, "worn", .3, round=.012) for u0, u1 in ((0, .14), (w - .14, w))]; [a.box(.14, w - .14, v, v + .13, -.1, -.004, "worn", .5, round=.01) for v in (0, h - .13)]; a.box(.14, w - .14, .13, h - .13, -.12, -.075, "steel", .4); c = (w / 2, h * .56)
        for R, d1 in ((.62, -.03), (.50, -.045)): a.disc(*c, R, -.09, d1, "rebar" if R > .6 else "steel", 40)
        for j in range(22): g = j * math.tau / 22; m2 = (c[0] + math.cos(g) * .65, c[1] + math.sin(g) * .65); a.box(m2[0] - .045, m2[0] + .045, m2[1] - .045, m2[1] + .045, -.08, -.028, "rebar", round=.006)
        for j in range(5): g = j * math.tau / 5 + .3; a.tube((*c, -.035), (c[0] + math.cos(g) * .5, c[1] + math.sin(g) * .5, -.035), .045, "worn", 8)
        a.disc(*c, .14, -.05, -.004, "casting", 20); a.disc(.42, .42, .2, -.09, -.02, "worn", 24); a.disc(w - .42, .42, .2, -.09, -.02, "worn", 24); a.tube((.42, .42, -.018), (w - .42, .42, -.018), .03, "copper", 8)
        for u in (.25, w - .25): a.tube((u, .13, -.03), (u, h - .13, -.03), .035, "pipe", 10)
        for u in (.07, w - .07): [a.bolt(u, .1 + j * .3, 0, .022) for j in range(int(h / .3))]
    q[4].box(0, q[4].w, 0, q[4].h, -.1, 0, "steel"); [q[4].disc(x, y, .16, -.05, -.0, "worn", 20) for x in (.5, 1.3) for y in (.5, 1.3)]
def planks(lo, hi, mat="wood"):
    core(lo, hi, .08); q = sides(lo, hi)
    for a in q[:4]: a.box(0, a.w, 0, a.h, -.08, -.01, "beam", round=.01); [a.disc(u, a.h / 2, .1, -.06, -.002, "wood", 12, r.random()) for u in spread(a.w, .8)]
    for a in q[4:]:
        up = a.h > a.w; n = round((a.h if up else a.w) / .30); e = (a.h if up else a.w) / n
        for i in range(n): b = dict(tint=r.random(), grain=True, round=.010); z = -.022 * r.random() ** 2; a.box(.0, a.w, i * e + .008, (i + 1) * e - .008, -.07, z, mat, **b) if up else a.box(i * e + .008, (i + 1) * e - .008, 0, a.h, -.07, z, mat, **b); [a.bolt(*((x, (i + .5) * e) if up else ((i + .5) * e, x)), z, .018) for x in (.12, (a.w if up else a.h) - .12)]
def stone_step(lo, hi, mat="stone", top="stonedark"):
    plain_core(lo, hi, .08)
    for k, a in enumerate(sides(lo, hi)): long = a.w > 1.2 or a.h > 1.2; masonry(a, 0, a.w, 0, a.h, top if k == 4 else mat, .75 if long else .5, max(.25, min(.3, a.h)) if k < 4 else a.h if a.h < 1 else .7, .02)
def mill_block(lo, hi):
    plain_core(lo, hi, .1)
    for k, a in enumerate(sides(lo, hi)): masonry(a, 0, a.w, 0, a.h, "stone" if k < 4 else "stonedark", .85, .55 if k < 4 else .8, .045)

# -- DRY DOCK.
def dock_wall(lo, hi):
    for k, a in enumerate(sides(lo, hi)):
        if k == 5: continue
        if k == 4: a.box(0, a.w, 0, a.h, -.1, 0, "concrete", .5); continue
        if not inward(a, lo, hi): continue
        w, h = a.w, a.h; n = round(w / 4.4); e = w / n; a.face([(0, 0, -.14), (w, 0, -.14), (w, h, -.14), (0, h, -.14)], "dark"); side = 0 if abs(a.r.x) > .5 else 1
        x = decal(17, 2.2, 90, lambda im, d, W, H, px: stencil(im, ("DRY DOCK 7", "NO WAY OUT")[side], (.2 * px, .08 * px, W - .2 * px, H - .08 * px), CREAM)); st = (*x, w / 2 - 8.5, 2.05, 17, 2.2)
        for i in range(n):
            u0, u1 = i * e, (i + 1) * e
            for v0, v1 in ((0, .9), (1.12, 2.0), (2.0, 4.4)): a.stamp = st if v0 == 2 else None; a.box(u0 + .015, u1 - .015, v0 + .012, v1 - .012, -.12, -.012 - .01 * r.random(), "concretewall", r.random(), round=.025); a.stamp = None
            [a.disc(u0 + x2, y, .035, -.05, -.030, "pit", 10) for x2 in (.5, e - .5) for y in (.45, 1.55, 2.5, 3.9)]
            if i % 3 == 1: # A ladder in the wall.
                c = (u0 + u1) / 2; a.box(c - .34, c + .34, .1, 4.4, -.12, -.055, "pit"); [a.tube((c + s2, .1, -.03), (c + s2, 4.5, -.03), .028, "yellowpaint", 8) for s2 in (-.28, .28)]; [a.tube((c - .28, .3 + j * .3, -.03), (c + .28, .3 + j * .3, -.03), .02, "yellowpaint", 7) for j in range(14)]
            elif i % 3 == 2: # Old tyres, for ships that come too close.
                for du in (-.75, .75): c = ((u0 + u1) / 2 + du, 1.05); a.tube((c[0], c[1] + .5, -.03), (c[0], 2.1, -.03), .014, "worn", 6); [a.tube((c[0] + math.cos(g * math.tau / 20) * .42, c[1] + math.sin(g * math.tau / 20) * .42, -.075), (c[0] + math.cos((g + 1) * math.tau / 20) * .42, c[1] + math.sin((g + 1) * math.tau / 20) * .42, -.075), .115 - .05, "rubber", 8, .5, False) for g in range(20)]
        a.box(0, w, .9, 1.12, -.12, -.004, "hazard", round=.01); a.box(0, w, 4.4, 4.62, -.12, -.03, "pit"); [a.tube((0, y, -.05), (w, y, -.05), R, m2, 12) for y, R, m2 in ((4.45, .04, "pipe"), (4.56, .045, "copper"))]
        a.box(0, w, 4.64, h, -.12, 0, "concrete", round=.03); a.box(0, w, h - .16, h - .04, -.05, .002, "yellowpaint")
def plates(a, mat, wide, tall, stamp=None, rivets=True, flat=-.004):
    n, k = max(1, round(a.w / wide)), max(1, round(a.h / tall)); e, g = a.w / n, a.h / k; keep = a.stamp; a.stamp = stamp
    for j in range(k):
        for i in range(n): a.box(i * e + .006, (i + 1) * e - .006, j * g + .006, (j + 1) * g - .006, -.07, flat - .012 * r.random(), mat, r.random(), round=.008)
        for i in range(n) if rivets else (): [a.bolt(i * e + x, j * g + .06 + m2 * (g - .12) / max(1, round(g / .2)), flat - .006, .014, mat) for x in (.05, e - .05) for m2 in range(max(1, round(g / .2)) + 1)]
    a.stamp = keep
def hull(lo, hi):
    core(lo, hi, .09); q = sides(lo, hi)
    for k, a in enumerate(q):
        st = None
        if k < 4 and a.w > 15:
            def draw(im, d, W, H, px): stencil(im, "WIDOWMAKER", (W * .62, H * .22, W * .90, H * .68), CREAM); d.rectangle((0, H * .86, W, H * .93), fill=(*CREAM, 255)); [stencil(im, str(8 - j), (W * .955, H * (.10 + .15 * j), W * .965, H * (.19 + .15 * j)), CREAM, False) for j in range(5)]
            st = (*decal(a.w, a.h, 90, draw), 0, 0, a.w, a.h)
        plates(a, "steel" if k == 4 else "keel" if k == 5 else "hull", 1.8, 1.3 if k > 3 else .65, st)
        if k < 4 and a.w > 5: # Round windows, some with somebody awake behind them.
            for u in spread(a.w, 2.1): m2 = "lit" if r.random() < .55 else "glass"; a.disc(u, a.h * .52, .19, -.09, .0, "worn", 22); a.disc(u, a.h * .52, .145, -.02, .0012, m2, 20); [a.bolt(u + math.cos(g * .785) * .168, a.h * .52 + math.sin(g * .785) * .168, 0, .010) for g in range(8)]
        if k == 4:
            for u in (.10, a.w - .10): a.box(u - .1, u + .1, 0, a.h, -.05, .0015, "yellowpaint")
            for v in spread(a.h, 6): a.h > 10 and [a.box(a.w / 2 - 1.2, a.w / 2 + 1.2, v - 1.3, v + 1.3, -.05, -.002, "keel", round=.02), a.box(a.w / 2 - .02, a.w / 2 + .02, v - 1.3, v + 1.3, -.04, .0, "pit"), [a.box(a.w / 2 - 1.2, a.w / 2 + 1.2, v + x, v + x + .05, -.04, .001, "steel") for x in (-.8, 0, .8)]]
def keel(lo, hi):
    core(lo, hi, .09); q = sides(lo, hi); long = hi.z - lo.z > 5
    for k, a in enumerate(q):
        plates(a, "keel", 1.8, .9, None, k < 4)
        if not long and k < 4: a.box(0, a.w, a.h - .35, a.h - .12, -.05, .0, "cabin"); [a.box(a.w / 2 - .12 + x, a.w / 2 + .12 + x, .1, a.h - .5, -.05, -.02, "steel", round=.02) for x in (-.3, .3)]
        if long and k == 5: [a.box(x - .05, x + .05, 0, a.h, -.05, .0, "steel", round=.01) for x in (.6, a.w - .6)]
def cabin(lo, hi):
    core(lo, hi, .1); q = sides(lo, hi)
    for a in q[:4]:
        plates(a, "cabin", 1.3, 1.15, None, False); w, h = a.w, a.h; a.box(0, w, 0, .09, -.06, .0, "keel"); a.box(0, w, h - .09, h, -.06, .0, "keel")
        for u in spread(w, .95):
            if h < 1.6: window(a, u, h * .34, .6, h * .44, "steel", "lit" if r.random() < .7 else "glass", cross=False, z=-.002); continue
            if w > 3 and abs(u - w * .5) < .5: a.box(u - .42, u + .42, .1, 1.95, -.09, .004, "keel", round=.03); a.disc(u, 1.45, .15, -.04, .006, "lit", 20); a.tube((u + .3, .9, .0), (u + .3, 1.2, .0), .022, "worn", 8); continue
            window(a, u, h * .52, .62, h * .30, "steel", "lit" if r.random() < .75 else "glass", cross=False, z=-.002)
        for u in (w * .2, w * .8): h > 2 and [a.disc(u, .62, .24, -.05, -.0, "redpaint", 26), a.disc(u, .62, .13, -.02, .001, "cabin", 20)]
    q[4].box(0, q[4].w, 0, q[4].h, -.1, 0, "cabin", .3); q[5].box(0, q[5].w, 0, q[5].h, -.1, 0, "cabin", .3)
def girder(lo, hi):
    core(lo, hi, .09, "pit"); q = sides(lo, hi)
    for a in q[:4]:
        w, h = a.w, a.h; [a.box(0, w, v0, v1, -.09, 0, "girder", round=.01) for v0, v1 in ((0, .18), (h - .18, h))]
        if w < 3: a.box(0, w, .18, h - .18, -.09, -.01, "hazard"); continue
        n = round(w / 1.25); e = w / n
        for i in range(n): u = i * e; a.box(u, u + .10, .18, h - .18, -.09, -.004, "girder"); b = ((u + .1, .18), (u + e, h - .18)) if i % 2 else ((u + .1, h - .18), (u + e, .18)); a.tube((*b[0], -.04), (*b[1], -.04), .042, "girder", 6); [a.bolt(u + .05, y, 0, .02) for y in (.05, .13, h - .13, h - .05)]
        x = text(7, .62, 90, "HELLMARINE  40 T", BLACK); a.stamp = (*x, w / 2 - 3.5, .24, 7, .62); a.box(w / 2 - 3.6, w / 2 + 3.6, .2, h - .2, -.09, -.002, "girder"); a.stamp = None
    for a in q[4:]: a.box(0, a.w, 0, a.h, -.09, -.02, "girder"); [a.box(u - .06, u + .06, 0, a.h, -.05, 0, "girder", .8) for u in spread(a.w, 1.4)]
def hook(lo, hi):
    if hi.y - lo.y > 3: return machine(lo, hi)
    core(lo, hi, .08); q = sides(lo, hi)
    for a in q[:4]:
        w, h = a.w, a.h; a.box(0, w, h * .52, h, -.08, 0, "hazard", round=.02); a.disc(w / 2, h * .76, w * .36, -.05, .0, "worn", 26); a.disc(w / 2, h * .76, w * .1, -.02, .002, "casting", 12); a.box(w * .36, w * .64, h * .36, h * .52, -.08, -.01, "casting", round=.02); a.box(0, w, 0, h * .36, -.08, -.07, "pit")
        [a.tube((w / 2 + math.cos(g0) * w * .30, h * .2 + math.sin(g0) * w * .30, -.03), (w / 2 + math.cos(g0 - .35) * w * .30, h * .2 + math.sin(g0 - .35) * w * .30, -.03), .05, "worn", 8, .5, False) for g0 in [1.57 - i * .35 for i in range(12)]]
    [a.box(0, a.w, 0, a.h, -.08, 0, "yellowpaint") for a in q[4:]]
def concrete_step(lo, hi):
    core(lo, hi, .08, "concrete")
    for k, a in enumerate(sides(lo, hi)):
        n = max(1, round(a.w / 3)); e = a.w / n; [a.box(i * e + .008, (i + 1) * e - .008, 0, a.h, -.08, -.008 * r.random(), "concretewall", r.random(), round=.02) for i in range(n)]
        if k == 4: [a.box(u, u + .09, 0, a.h, -.05, .0015, "yellowpaint") for u in ((.0, a.w - .09) if a.w < a.h else ())]
def tall_pillar(lo, hi): # The leg of a crane, or a post under a floor.
    if hi.y - lo.y < 4: return pillar(lo, hi)
    core(lo, hi, .1); q = sides(lo, hi)
    for a in q[:4]:
        w, h = a.w, a.h; a.box(.1, w - .1, 0, h, -.1, -.04, "girder", .3); [a.box(u, u + .13, 0, h, -.1, 0, "girder", .6, round=.008) for u in (0, w - .13)]; a.box(.13, w - .13, .3, 1.5, -.1, -.03, "hazard"); n = int(h / 1.05)
        for j in range(n): v = j * h / n; a.box(.13, w - .13, v, v + .12, -.1, -.008, "girder", round=.008); b = ((.13, v + .12), (w - .13, v + h / n)) if j % 2 else ((w - .13, v + .12), (.13, v + h / n)); j > 1 and a.tube((*b[0], -.03), (*b[1], -.03), .028, "girder", 6); [a.bolt(u, v + .06 + m2 * .33, 0, .02) for u in (.065, w - .065) for m2 in range(3)]
        x = text(.5, .5, 100, "7", CREAM); a.stamp = (*x, w / 2 - .25, 1.72, .5, .5); a.box(w / 2 - .27, w / 2 + .27, 1.7, 2.24, -.06, -.006, "pit"); a.stamp = None
    [a.box(0, a.w, 0, a.h, -.1, 0, "girder") for a in q[4:]]

# -- DEAD HOTEL.
WALLS3 = ("pinkwall", "mintwall", "sandwall")
def scrawl(words, colour, w=3.2, h=1.1): return text(w, h, 80, words, colour, False)
def hotel_front(a, w, h, paint, seed_words=()):
    """Plaster with openings: dark ones, boarded ones and doors without a handle."""
    a.face([(0, 0, -.12), (w, 0, -.12), (w, h, -.12), (0, h, -.12)], "pit"); n = max(1, round(w / 2.9)); e = w / n; floors = 2 if h > 4.5 and h < 6 else max(1, round(h / 3.2)); g = h / floors
    for f in range(floors):
        for i in range(n):
            u0, u1, v0, v1 = i * e, (i + 1) * e, f * g, (f + 1) * g; c = (u0 + u1) / 2; k = r.random(); ww, wh = min(1.7, e - .9), g * .62; y0 = 0 if (k < .3 and f == 0) or (f and h > 4.5) else g * .30; y1 = min(g - .42, y0 + wh + (0 if y0 else .55)); st = None
            if k > .8 and seed_words: q2 = seed_words[(i + f) % len(seed_words)]; st = (*scrawl(*q2, min(3.2, e - .3), 1.0), c - min(3.2, e - .3) / 2, v0 + g * .34, min(3.2, e - .3), 1.0); a.stamp = st; a.box(u0 + .005, u1 - .005, v0, v1 - .16, -.11, -.014, paint, .5, round=.012); a.stamp = None; a.box(u0, u1, v1 - .16, v1, -.1, 0, "trimold", round=.015); continue
            for x0, x1, z0, z1 in ((u0, c - ww / 2, 0, g - .16), (c + ww / 2, u1, 0, g - .16), (c - ww / 2, c + ww / 2, y1, g - .16), (c - ww / 2, c + ww / 2, 0, y0)): z1 - z0 > .02 and a.box(x0, x1, v0 + z0, v0 + z1, -.11, -.014, paint, .5)
            a.box(u0, u1, v1 - .16, v1, -.1, 0, "trimold", round=.015); a.box(c - ww / 2 - .1, c + ww / 2 + .1, v0 + y1, v0 + y1 + .1, -.05, .0, "trimold", round=.01); y0 and a.box(c - ww / 2 - .1, c + ww / 2 + .1, v0 + y0 - .07, v0 + y0, -.05, .0, "trimold", round=.01); k2 = r.random()
            if k2 < .42: # Boards over it.
                for j in range(int((y1 - y0) / .34)): z = v0 + y0 + .12 + j * .34 + r.uniform(-.04, .04); b = r.uniform(-.09, .09); p = [(c - ww / 2 - .12, z - b, -.028), (c + ww / 2 + .12, z + b, -.028), (c + ww / 2 + .12, z + b + .2, -.028), (c - ww / 2 - .12, z - b + .2, -.028)]; a.face(p, "wood", r.random() * .5); [a.face([p[m2], p[(m2 + 1) % 4], (*p[(m2 + 1) % 4][:2], -.07), (*p[m2][:2], -.07)], "wood", .3) for m2 in range(4)]; [a.bolt(c + s2 * (ww / 2 + .05), z + .1 + s2 * b, -.028, .014) for s2 in (-1, 1)]
            elif k2 < .74: # Glass, broken.
                a.box(c - .025, c + .025, v0 + y0, v0 + y1, -.1, -.06, "trimold"); [a.box(c + s2 * ww / 2 - .03, c + s2 * ww / 2 + .03, v0 + y0, v0 + y1, -.1, -.05, "trimold") for s2 in (-1, 1)]
                for s2 in (-1, 1): z = r.uniform(.3, .9) * (y1 - y0); x0, x1 = (c - ww / 2, c) if s2 < 0 else (c, c + ww / 2); a.face([(x0, v0 + y0, -.085), (x1, v0 + y0, -.085), (x1, v0 + y0 + z * r.uniform(.4, 1), -.085), ((x0 + x1) / 2, v0 + y0 + z * r.uniform(.3, .7), -.085), (x0, v0 + y0 + z, -.085)], "glass")
            else: a.face([(c - ww / 2, v0 + y0, -.105), (c + ww / 2, v0 + y0, -.105), (c + ww / 2, v0 + y1, -.105), (c - ww / 2, v0 + y1, -.105)], "lit" if r.random() < .25 else "pit"); [a.tube((c - ww / 2 + j * ww / 5, v0 + y0, -.05), (c - ww / 2 + j * ww / 5, v0 + y1, -.05), .014, "worn", 6) for j in range(1, 5)]
            if f and h > 4.5: a.box(c - ww / 2 - .25, c + ww / 2 + .25, v0 + .0, v0 + .10, -.05, .002, "concrete", round=.01); a.tube((c - ww / 2 - .2, v0 + .95, -.02), (c + ww / 2 + .2, v0 + .95, -.02), .025, "worn", 8); [a.tube((c - ww / 2 - .2 + j * (ww + .4) / 8, v0 + .1, -.02), (c - ww / 2 - .2 + j * (ww + .4) / 8, v0 + .95, -.02), .012, "worn", 6) for j in range(9)]
WORDS3 = (("NO VACANCY", (170, 40, 40)), ("CHECK OUT", (40, 36, 48)), ("RUN", (200, 50, 40)), ("ROOM 101", (40, 60, 90)), ("SORRY WE ARE DEAD", (60, 40, 60)))
def hotel_wall(lo, hi):
    for k, a in enumerate(sides(lo, hi)):
        if k == 5: continue
        if k == 4: a.box(0, a.w, 0, a.h, -.1, 0, "concrete", .6); continue
        if not inward(a, lo, hi): continue
        third = a.w / 4 # In parts, each in its own colour.
        for i in range(4): b = Side(a.at(i * third, 0), a.r, a.u, third, a.h); hotel_front(b, third, a.h, WALLS3[(i + k) % 3], WORDS3[i:] + WORDS3[:i]); b.box(-.0, .16, 0, a.h, -.1, 0, "trimold", round=.02)
        u = a.w * (.30 if k % 2 else .62); neon_sign(a, u - 1.9, u + 1.9, 3.15, 4.15, ("HOTEL", "BAR", "POOL", "CASINO")[k % 4], (PINK, CYAN)[k % 2])
def plaster(lo, hi):
    core(lo, hi, .1, "concrete"); q = sides(lo, hi); paint = r.choice(WALLS3)
    for a in q[:4]:
        w, h = a.w, a.h
        if w < 1: a.box(0, w, 0, h, -.1, 0, "concrete", round=.02); continue
        if h > 5 or (h > 2.5 and w > 2 and hi.x - lo.x > 2 and hi.z - lo.z > 2): hotel_front(a, w, h, paint, WORDS3); continue
        st = None
        if w > 2.6 and h > 2 and r.random() < .7: k2 = WORDS3[r.randrange(5)]; st = (*scrawl(*k2, 2.5, .8), w / 2 - 1.25, 1.05, 2.5, .8)
        a.stamp = st; a.box(0, w, 0, h - .10, -.1, -.006, paint, .5, round=.012); a.stamp = None; a.box(0, w, h - .10, h, -.1, 0, "concrete", round=.02); a.box(0, w, 0, .14, -.05, .0, "trimold", round=.012)
        for _ in range(int(w * h / 3)): # Where the plaster fell off there are bricks.
            u, v = r.uniform(.3, w - .3), r.uniform(.3, h - .4); [a.box(u + (i % 3 - 1.5) * .3 + (i // 3 % 2) * .12, u + (i % 3 - 1.5) * .3 + .27 + (i // 3 % 2) * .12, v + i // 3 * .15, v + i // 3 * .15 + .13, -.05, -.002, "brick", r.random(), round=.01) for i in range(9) if r.random() < .75 and .02 < u + (i % 3 - 1.5) * .3 and u + (i % 3 - 1.5) * .3 + .4 < w and v + i // 3 * .15 + .15 < h - .1]
    for a in q[4:]: a.box(0, a.w, 0, a.h, -.1, 0, "concrete", round=.02)
def slab(lo, hi):
    core(lo, hi, .08, "concrete"); q = sides(lo, hi)
    for a in q[:4]:
        a.box(0, a.w, 0, a.h, -.08, -.012, "concrete", r.random(), round=.02)
        for u in spread(a.w, .55): r.random() < .55 and a.tube((u, a.h * .35, -.05), (u + r.uniform(-.04, .04), a.h * .35 + r.uniform(-.05, .05), .0), .013, "rebar", 6)
    t = q[4]; n, k = max(1, round(t.w / 1.75)), max(1, round(t.h / 1.75)); e, g = t.w / n, t.h / k; [t.box(i * e + .01, (i + 1) * e - .01, j * g + .01, (j + 1) * g - .01, -.06, -.010 * r.random(), "terrace" if (i * 7 + j * 3) % 5 < 2 else "concrete", r.random(), round=.015) for i in range(n) for j in range(k)]
    b = q[5]; b.box(0, b.w, 0, b.h, -.08, -.05, "concrete", .2); [b.box(u - .12, u + .12, 0, b.h, -.08, 0, "concrete", .5, round=.02) for u in spread(b.w, 1.75)]
def raw_pillar(lo, hi):
    core(lo, hi, .08, "concrete")
    for a in sides(lo, hi):
        w, h = a.w, a.h; k = r.random(); a.box(0, w, 0, h, -.08, -.004, "concrete", r.random(), round=.03)
        if h > 1 and k < .6: v = r.uniform(.3, h - .9); a.box(w * .12, w * .72, v, v + .5, -.05, -.0025, "pit", round=.02); [a.tube((u, v - .05, -.006), (u, v + .55, -.006), .014, "rebar", 6) for u in (w * .25, w * .45, w * .62)]
def tiled(lo, hi, mat="pool"):
    core(lo, hi, .03, "concrete")
    for k, a in enumerate(sides(lo, hi)):
        a.box(0, a.w, 0, a.h, -.03, 0, mat, .5)
        if k == 4 and a.h > 4 and a.w > 4: # Lines on the bottom, and what the rain left.
            [a.box(.6, a.w - .6, v - .11, v + .11, -.02, .001, "oldblue") for v in (a.h * .2, a.h * .5, a.h * .8)]; [a.disc(r.uniform(1, a.w - 1), r.uniform(1, a.h - 1), .16, -.02, .002, "casting", 20) for _ in range(3)]
        if k < 4 and a.w > 4 and a.h > 1: a.box(0, a.w, a.h - .22, a.h - .10, -.02, .001, "oldblue"); x = text(1.5, .42, 90, "1.5 M", (30, 60, 90), False); [(setattr(a, "stamp", (*x, u - .75, a.h - .75, 1.5, .42)), a.box(u - .75, u + .75, a.h - .75, a.h - .33, -.02, .001, "trimold"), setattr(a, "stamp", None)) for u in (a.w * .25, a.w * .75)]
def pylon(lo, hi):
    core(lo, hi, .1); q = sides(lo, hi)
    for k, a in enumerate(q[:4]):
        w, h = a.w, a.h; a.box(0, w, 0, 1.5, -.1, -.006, "pool", .5); [a.box(u, u + .14, 1.5, h, -.1, 0, "trimold", round=.015) for u in (0, w - .14)]; a.box(.14, w - .14, 1.5, h, -.1, -.05, "pinkwall"); a.box(0, w, h - .14, h, -.1, 0, "trimold", round=.015)
        neon_sign(a, .22, w - .22, 3.65, 5.35, "DEAD", (PINK, CYAN)[k % 2]); neon_sign(a, .22, w - .22, 2.45, 3.55, "HOTEL", (CYAN, PINK)[k % 2]); [a.disc(.07 if j < 13 else w - .07, 1.7 + (j % 13) * .29, .035, -.02, .001, "bulb" if r.random() < .7 else "pit", 10) for j in range(26)]; x = text(1.5, .4, 90, "NO VACANCY", (170, 40, 40)); a.stamp = (*x, w / 2 - .75, 1.8, 1.5, .4); a.box(w / 2 - .8, w / 2 + .8, 1.75, 2.25, -.06, -.01, "trimold"); a.stamp = None
    [a.box(0, a.w, 0, a.h, -.1, 0, "concrete") for a in q[4:]]
def rusty_rail(lo, hi):
    core(lo, hi, .085, "pit"); q = sides(lo, hi)
    for a in q[:5]:
        w, h = a.w, a.h
        if w < .5 or h < .5: a.box(0, w, 0, h, -.08, 0, "trimold", round=.02); continue
        a.box(0, w, h - .13, h, -.08, 0, "trimold", round=.025); a.box(0, w, 0, .10, -.08, 0, "trimold", round=.015); n = max(2, round(w / .24)); e = w / n
        for i in range(n): r.random() < .9 and [a.tube((i * e + e / 2, z0, -.045), (i * e + e / 2, z1, -.045), R, "trimold", 10) for z0, z1, R in ((.10, .20, .06), (.20, .42, .078), (.42, .60, .045), (.60, h - .13, .06))]
def planter(lo, hi):
    core(lo, hi, .08, "concrete")
    for k, a in enumerate(sides(lo, hi)):
        if k > 3: a.box(0, a.w, 0, a.h, -.08, -.0, "terrace", round=.02); continue
        a.box(0, a.w, 0, a.h - .14, -.08, -.02, r.choice(WALLS3), .5, round=.02); a.box(0, a.w, a.h - .14, a.h, -.08, 0, "trimold", round=.02); [a.box(u - .3, u + .3, .2, a.h - .3, -.05, -.004, "pool", .5, round=.01) for u in (spread(a.w, .8) if a.w > 1 else ())]
def vending(lo, hi):
    core(lo, hi, .09); q = sides(lo, hi); front = [a for a in q[:4] if a.w > 1.1]
    for a in q[:4]:
        w, h = a.w, a.h; a.box(0, w, 0, h, -.09, -.012, "vend", .5, round=.03)
        if a not in front: continue
        a.box(.08, w * .70, .52, h - .34, -.09, -.004, "worn", round=.012); a.face([(.13, .57, -.003), (w * .70 - .05, .57, -.003), (w * .70 - .05, h - .39, -.003), (.13, h - .39, -.003)], "litcold"); neon_sign(a, .08, w - .08, h - .30, h - .05, "HELL COLA", HOT, False)
        for j in range(5): a.box(.13, w * .70 - .05, .60 + j * .24, .615 + j * .24, -.02, .0, "worn"); [a.disc(.2 + i * .105, .71 + j * .24, .040, -.02, .002, r.choice(("can", "vend", "oldblue", "oldgreen")), 10) for i in range(6) if r.random() < .8]
        a.box(w * .74, w - .08, 1.0, 1.55, -.06, -.002, "casting", round=.01); [a.disc(w * .80 + i * .07, 1.42 - j * .08, .02, -.02, .0, "ledamber", 8) for i in range(3) for j in range(3)]; a.box(w * .1, w * .66, .14, .40, -.06, -.002, "pit", round=.02)
    q[4].box(0, q[4].w, 0, q[4].h, -.09, 0, "vend")
def pool_step(lo, hi): tiled(lo, hi)
def hotel_step(lo, hi):
    if lo.y < -.5: return tiled(lo, hi)
    core(lo, hi, .08, "concrete")
    for k, a in enumerate(sides(lo, hi)): a.box(0, a.w, 0, a.h, -.08, -.008, "terrace" if k == 4 else "concrete", r.random(), round=.02); k < 4 and a.box(0, a.w, a.h - .06, a.h, -.05, 0, "trimold", round=.012)

# -- OLD TOWN.
PAINT4 = dict(RedHouse="oldred", BlueHouse="oldblue", YellowHouse="oldyellow", GreenHouse="oldgreen"); SHOPS = (("BAR", PINK), ("CASINO", AMBER), ("TATTOO", CYAN), ("PAWN", LIME), ("HOTEL", HOT), ("RUM", AMBER), ("CLUB 13", PINK), ("GUNS", HOT), ("LIQUOR", LIME), ("MOTEL", CYAN)); shop = [0]
def coping(a, v, h=.14): a.box(0, a.w, v, v + h, -.1, 0, "trim", round=.03)
def front(a, w, h, paint, busy=.6, sign=True):
    """The face of a house: a dark foot, tall windows with shutters, doors, a white edge, and perhaps a bar."""
    a.box(0, w, 0, h, -.1, -.022, paint, .5); a.box(0, w, 0, .42, -.06, -.004, "stonedark", .3, round=.015); [a.box(u, u + .2, .42, h - .2, -.06, .0, "trim", round=.02) for u in (0, w - .2)]; coping(a, h - .2, .2); fl = max(1, int((h - .3) / 2.6)); g = (h - .25) / fl; us = spread(w - .5, 1.75); shutters = "shutter" if paint != "oldgreen" else "shutterred"; bar = w > 3.4 and sign and r.random() < .75; mid = len(us) // 2
    for f in range(fl):
        if f: a.box(.2, w - .2, f * g + .02, f * g + .14, -.05, .0, "trim", round=.02)
        for i, u in enumerate(us):
            u += .25; on = r.random() < busy; light = r.choice(("lit", "lit", "lit", "litcold")) if on else "glass"
            if not f and (i % 2 == mid % 2 or bar): doorway(a, u, .95, 2.15, light=light if bar or r.random() < .4 else None) if i == mid or not bar else window(a, u, .62, 1.05, 1.5, inside=light)
            else: window(a, u, f * g + .85, .72, min(1.35, g - 1.15), inside=light, shutters=shutters if w / len(us) > 1.62 else None)
    if bar: name, colour = SHOPS[shop[0] % len(SHOPS)]; shop[0] += 1; L = min(w - .6, max(1.5, len(name) * .52)); neon_sign(a, w / 2 - L / 2, w / 2 + L / 2, 2.42, 3.12, name, colour); h > 5 and neon_sign(a, .28, .78, 2.0, 4.6, name[:6], colour)
def town_house(lo, hi, look):
    paint = PAINT4[look]; core(lo, hi, .1, "pit"); q = sides(lo, hi); high = lo.y > 3; thin = min(hi.x - lo.x, hi.z - lo.z) < .5
    if look == "RedHouse" and high and (hi.x - lo.x > 8 or (abs(lo.x + hi.x) < .1 and abs(lo.z + hi.z) < .1)): # The roof of the market.
        for k, a in enumerate(q): a.box(0, a.w, 0, a.h, -.1, 0 if k == 4 else -.01, "clay" if k == 4 else "trim" if k < 4 else "wood", .5); k < 4 and coping(a, a.h - .12, .12); k == 5 and [a.box(u - .07, u + .07, 0, a.h, -.05, .0, "beam", round=.01) for u in spread(a.w, 1)]
        return
    for a in q[:4]:
        w, h = a.w, a.h
        if not high: front(a, w, h, paint); continue
        a.box(0, w, 0, h, -.1, -.022, paint, .5); coping(a, h - .16, .16); [a.box(u, u + .14, 0, h - .16, -.06, .0, "trim", round=.02) for u in (0, w - .14)]
        if w > 2 and h > .85 and not thin: [window(a, u + .3, .18, .5, h - .5, inside="lit" if r.random() < .5 else "glass", cross=False) for u in spread(w - .6, 1.7)]
        elif w > 1 and h > .6: a.disc(w / 2, h * .45, min(.26, h * .3), -.05, .0, "trim", 24); a.disc(w / 2, h * .45, min(.19, h * .22), -.02, .001, "lit" if r.random() < .6 else "glass", 22)
    t = q[4]; t.box(0, t.w, 0, t.h, -.1, 0 if thin or high else -.012, "trim" if thin or high else "roofdeck", .5); not (thin or high) and [t.box(*b, -.06, .0, "trim", round=.02) for b in ((0, t.w, 0, .16), (0, t.w, t.h - .16, t.h), (0, .16, .16, t.h - .16), (t.w - .16, t.w, .16, t.h - .16))]; q[5].box(0, q[5].w, 0, q[5].h, -.1, 0, paint)
def town_wall(lo, hi):
    row = ["RedHouse", "YellowHouse", "BlueHouse", "GreenHouse"]
    for k, a in enumerate(sides(lo, hi)):
        if k == 5: continue
        if k == 4: a.box(0, a.w, 0, a.h, -.1, 0, "trim", .6); continue
        if not inward(a, lo, hi): continue
        zside = abs(a.r.x) > .5; low = (a.at(0, 0).z < 0) if zside else (a.at(0, 0).x < 0); a.face([(0, 0, -.12), (a.w, 0, -.12), (a.w, a.h, -.12), (0, a.h, -.12)], "pit") # The same houses as the gables above: see old_town() in arena.cpp.
        for i in range(6):
            s0 = -21.5 + i * 7.3; s1 = s0 + 6.2; ends = (s0, s1) if low else (-s1, -s0); c = a.at(0, 0).x if zside else a.at(0, 0).z; d = a.r.x if zside else a.r.z; us = sorted((e - c) * d for e in ends); name = row[(i + (0 if zside else 1) + (0 if low else 2)) % 4]; u0, u1 = max(0, us[0]), min(a.w, us[1]); front(Side(a.at(u0, 0), a.r, a.u, u1 - u0, a.h), u1 - u0, a.h, PAINT4[name], .55)
            g0 = us[1]; g1 = min(a.w, g0 + 1.1) # The gate of an alley.
            if g1 - g0 > .5: a.box(g0, g1, 3.2, a.h, -.1, -.03, "brick", .5); [a.tube((g0 + j * (g1 - g0) / 6, 0, -.05), (g0 + j * (g1 - g0) / 6, 3.0, -.05), .02, "worn", 6) for j in range(1, 6)]; [a.box(g0, g1, y, y + .06, -.07, -.03, "worn") for y in (.3, 1.7, 3.0)]; a.face([(g0, 0, -.11), (g1, 0, -.11), (g1, 3.2, -.11), (g0, 3.2, -.11)], "pit")
def town_block(lo, hi):
    core(lo, hi, .08, "mortar")
    for k, a in enumerate(sides(lo, hi)):
        if k > 3: a.box(0, a.w, 0, a.h, -.08, 0, "trimold", round=.03); continue
        a.box(0, a.w, a.h - .16, a.h, -.08, 0, "trimold", round=.03); a.box(0, a.w, 0, .16, -.08, 0, "stonedark", round=.02); masonry(a, 0, a.w, .16, a.h - .16, "brick", .36, .13, .02)
def town_rail(lo, hi):
    core(lo, hi, .085, "pit"); q = sides(lo, hi)
    for a in q[:5]:
        w, h = a.w, a.h
        if w < .5 or h < .5: a.box(0, w, 0, h, -.08, 0, "trim", round=.02); continue
        a.box(0, w, h - .10, h, -.08, 0, "trim", round=.02); a.box(0, w, 0, .09, -.08, 0, "trim", round=.012); n = max(2, round(w / .5)); e = w / n
        for i in range(n): c = (i + .5) * e; [a.tube((c + math.cos(g * .628) * .17, h / 2 + math.sin(g * .628) * .2, -.03), (c + math.cos((g + 1) * .628) * .17, h / 2 + math.sin((g + 1) * .628) * .2, -.03), .016, "worn", 6, .5, False) for g in range(10)]; a.tube((i * e + .02, .09, -.03), (i * e + .02, h - .1, -.03), .018, "worn", 6); a.tube((c, .09, -.03), (c, h - .1, -.03), .012, "worn", 6)
def town_pillar(lo, hi):
    core(lo, hi, .08, "mortar")
    for k, a in enumerate(sides(lo, hi)):
        w, h = a.w, a.h
        if k > 3: a.box(0, w, 0, h, -.08, 0, "trim"); continue
        a.box(0, w, 0, h, -.08, -.022, "trimold", .5, round=.02); a.box(0, w, 0, .3, -.08, 0, "stonedark", round=.02); a.box(0, w, h - .22, h, -.08, 0, "trim", round=.02); [a.box(w * .2 + i * w * .22, w * .2 + i * w * .22 + w * .12, .42, h - .36, -.05, -.004, "trim", round=.012) for i in range(3)]

def ground(lo, hi):
    mat = {1: "sand", 2: "floor", 3: "terrace", 4: "cobble"}[FIELD]; t = Side((lo.x, 0, lo.z), (1, 0, 0), Z, hi.x - lo.x, hi.z - lo.z); nu, nv = round(t.w / 2), round(t.h / 2); e, g = t.w / nu, t.h / nv
    for i in range(nu):
        for k in range(nv): c = [(i * e, k * g, 0), ((i + 1) * e, k * g, 0), ((i + 1) * e, (k + 1) * g, 0), (i * e, (k + 1) * g, 0)]; quad([t.at(*p) for p in c], Y, mat, [(p[0] + lo.x + 50, p[1] + lo.z + 50) for p in c], [((p[0] + lo.x + 23) / 46, (p[1] + lo.z + 23) / 46) for p in c])
    if FIELD == 2: dock_floor()
    if FIELD == 4 and lo.x < -20:
        for x, z in ((-5, -5.5), (5, 5.5), (-11, 6), (11, -6), (-17, -16), (17, 16)): d = Side((x, 0, z), (1, 0, 0), Z, 1, 1); d.disc(0, 0, .42, -.05, .003, "casting", 36); [d.disc(math.cos(k * .785) * .24, math.sin(k * .785) * .24, .03, -.02, .0045, "black", 8) for k in range(8)]
def dock_floor(): # Rails of the cranes, drains, and lines and words of paint.
    px = 72; W = int(46 * px); im = Image.new("RGBA", (W, W), (0, 0, 0, 0)); d = ImageDraw.Draw(im); at = lambda x, z: ((x + 23) * px, (23 - z) * px)
    def rect(x0, z0, x1, z1, c): a, b = at(min(x0, x1), max(z0, z1)); e, f = at(max(x0, x1), min(z0, z1)); d.rectangle((a, b, e, f), fill=(*c, 255))
    def word(words, x, z, w, h, turn, c=CREAM): t = Image.new("RGBA", (int(w * px), int(h * px)), (0, 0, 0, 0)); stencil(t, words, (0, 0, w * px, h * px), c); t = t.rotate(turn, expand=True); a, b = at(x, z); im.alpha_composite(t, (int(a - t.size[0] / 2), int(b - t.size[1] / 2)))
    for sg in (-1, 1): rect(sg * 4.1 - .08, -15, sg * 4.1 + .08, 15, YELLOW); rect(-4.1, sg * 15 - .08, 4.1, sg * 15 + .08, YELLOW); [rect(sg * 12.93 - .55, -17 + i * 2, sg * 12.93 - .45, -16 + i * 2, CREAM) for i in range(17)]
    for i in range(24): a = -15 + i * 1.25; [d.polygon([at(sg * 4.2, a), at(sg * 4.2, a + .6), at(sg * 4.9, a + 1.1), at(sg * 4.9, a + .5)], fill=(*YELLOW, 255)) for sg in (-1, 1)]
    word("DOCK 7", -16.2, -14.2, 6, 1.5, 0); word("DOCK 7", 16.2, 14.2, 6, 1.5, 180); word("DANGER OVERHEAD", 8.4, -5.3, 5.4, .6, 0, YELLOW); word("DANGER OVERHEAD", -8.4, 5.3, 5.4, .6, 180, YELLOW); word("STAY BACK", -5.9, 6, 4, .8, 90, YELLOW); word("STAY BACK", 5.9, -6, 4, .8, -90, YELLOW)
    soot = Image.new("L", (W, W), 0); q = ImageDraw.Draw(soot); joints = Image.new("L", (W, W), 0); j = ImageDraw.Draw(joints)
    for i in range(9):
        x, z, a = r.uniform(-19, 19), r.uniform(-19, 19), r.uniform(0, 6.28); bend = r.uniform(-.05, .05); p = [[], []]
        for k in range(60):
            for side in (0, 1): p[side].append(at(x + math.cos(a) * .8 * side, z - math.sin(a) * .8 * side))
            x += math.sin(a) * .22; z += math.cos(a) * .22; a += bend * .5
        for side in p: q.line(side, fill=r.randrange(60, 120), width=int(.2 * px), joint="curve")
    for k in range(-4, 6): c = (k * 5 - 2.5 + 23) * px; j.line((c, 0, c, W), fill=255, width=4); j.line((0, W - c, W, W - c), fill=255, width=4)
    im.save(os.path.join(TMP, "floor_ink.png")); Image.merge("RGB", (soot, joints, soot)).save(os.path.join(TMP, "floor_soot.png"))
    for x in (-12.93, 12.93): g = Side((x - .3, 0, -22), (1, 0, 0), Z, .6, 44); g.box(.0, .6, 0, 44, -.05, .002, "pit"); [g.box(u - .035, u + .035, 0, 44, -.03, .006, "worn", round=.004) for u in (.18, .42)]
    for z in (-17.5, 17.5): g = Side((-20, 0, z - .2), (1, 0, 0), Z, 40, .4); g.box(0, 40, 0, .4, -.05, .003, "casting"); [g.box(i * .16, i * .16 + .07, .05, .35, -.02, .0045, "black") for i in range(250)]

LOOK = {1: dict(Floor=ground, Wall=mill_wall, Stone=mill_stone, Brick=mill_brick, Machine=mill_engine, Deck=planks, Stair=stone_step, Block=mill_block), 2: dict(Floor=ground, Wall=dock_wall, Hull=hull, Keel=keel, Cabin=cabin, Yellow=lambda lo, hi: girder(lo, hi) if hi.x - lo.x > 20 else container(lo, hi, "Yellow"), Machine=hook, Tile=concrete_step, Pillar=tall_pillar),
    3: dict(Floor=ground, Wall=hotel_wall, Plaster=plaster, Tile=tiled, Sign=pylon, Deck=slab, Pillar=raw_pillar, Rail=rusty_rail, Stair=hotel_step, Block=planter, Machine=vending), 4: dict(Floor=ground, Wall=town_wall, Deck=planks, Stair=stone_step, Pillar=town_pillar, Rail=town_rail, Block=town_block, Machine=vending, **{k: (lambda name: lambda lo, hi: town_house(lo, hi, name))(k) for k in PAINT4})}[FIELD]
MAKE.update(LOOK)
