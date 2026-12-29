"""From light to the pictures of the game: compose.py <folder>. Makes sky.jpg, and works.jpg with works.json."""
import sys, json, math, os, numpy as np, cv2, shapely
from shapely.geometry import Polygon, box
from scipy import ndimage as nd
from PIL import Image
D = sys.argv[1]; sys.argv = ["x"]
from grade import grade, paper, bloom
LOW, TOP, EYE, FAR = -.11, .80, 2.2, 48.
def save(a, name, q): Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype("uint8")).save(f"{D}/{name}.jpg", quality=q, subsampling=2, optimize=True); print(name, a.shape, os.path.getsize(f"{D}/{name}.jpg") // 1000, "kB")
def fill(a, there, soft):
    """What nobody sees gets the colour next to it, so that it costs no bytes and no edge shows."""
    i = nd.distance_transform_edt(~there, return_distances=False, return_indices=True); b = a[i[0], i[1]]; g = np.stack([nd.gaussian_filter(b[..., k], soft) for k in range(3)], -1); d = np.clip((nd.distance_transform_edt(~there) - 3) / 6, 0, 1)[..., None]
    return b * (1 - d) + g * d
if "sky" in D or os.path.exists(f"{D}/sky.npy"):
    sky, far = np.load(f"{D}/sky.npy"), np.load(f"{D}/far.npy"); H, W = sky.shape[:2]
    if far.shape[:2] != (H, W): far = cv2.resize(far, (W, H), interpolation=cv2.INTER_AREA)
    save(grade(sky, far), "sky", 80)
if os.path.exists(f"{D}/near.npy"):
    a = np.load(f"{D}/near.npy"); H, W = a.shape[:2]; al = a[..., 3]; W3 = np.concatenate([al[:, -64:], al, al[:, :64]], 1)
    m = (W3 > .45).astype("uint8"); m = cv2.morphologyEx(m, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (7, 7))); m = cv2.morphologyEx(m, cv2.MORPH_OPEN, np.ones((2, 2), "uint8"))
    n, lab, st, _ = cv2.connectedComponentsWithStats(m, connectivity=4); keep = lab == 1 + np.argmax(st[1:, 4]); m = keep.astype("uint8")
    big = cv2.resize(m, None, fx=2, fy=2, interpolation=cv2.INTER_NEAREST); cs, hi = cv2.findContours(big, cv2.RETR_CCOMP, cv2.CHAIN_APPROX_NONE); shapes = []
    line = lambda c: [(p[0][0] / 2 + .25 - 64, p[0][1] / 2 + .25) for p in cv2.approxPolyDP(c, 1.5, True)]
    for i, c in enumerate(cs):
        if hi[0][i][3] >= 0 or cv2.contourArea(c) < 200: continue
        holes = []; j = hi[0][i][2]
        while j >= 0:
            if cv2.contourArea(cs[j]) > 4 * 90 and len(line(cs[j])) > 2: holes.append(line(cs[j]))
            j = hi[0][j][0]
        shapes.append(Polygon(line(c), holes).buffer(0))
    all_ = shapely.unary_union(shapes); corners, faces, seen = [], [], {}
    for k in range(64):
        part = all_.intersection(box(W * k / 64, 0, W * (k + 1) / 64, H))
        for g in getattr(part, "geoms", [part]):
            if g.geom_type != "Polygon" or g.area < 1: continue
            for t in shapely.constrained_delaunay_triangles(g).geoms:
                f = []
                for x, y in list(t.exterior.coords)[:3]:
                    q = (round(x, 2), round(y, 2))
                    if q not in seen:
                        seen[q] = len(corners); u, v = q[0] / W, q[1] / H; an = u * math.tau; corners.append((FAR * math.sin(an), EYE + FAR * (TOP + (LOW - TOP) * v), FAR * math.cos(an), 0, 1, 0, u, v))
                    f.append(seen[q])
                if len(set(f)) == 3: faces.append(f)
    for k in range(64): # The ground goes on below the picture, for who looks over the wall from high up.
        o = len(corners)
        for i, y in ((k, EYE + FAR * LOW + .02), (k + 1, EYE + FAR * LOW + .02), (k + 1, -11), (k, -11)): an = i / 64 * math.tau; corners.append((FAR * math.sin(an), y, FAR * math.cos(an), 0, 1, 0, i / 64, .999))
        faces += [[o, o + 1, o + 2], [o, o + 2, o + 3]]
    json.dump(dict(works=dict(corners=corners, faces=faces)), open(f"{D}/works.json", "w")); print("works", len(faces), "triangles", len(corners), "corners")
    there = m[:, 64:-64] > 0; sky = np.load(f"{D}/sky.npy"); h, w = sky.shape[:2]
    up = np.arctan(TOP + (LOW - TOP) * (np.arange(H) + .5) / H); row = np.clip((1.45 - up) / 1.57 * h, 0, h - 1).astype(int); col = ((np.arange(W) + .5) / W * w).astype(int) % w; behind = sky[row][:, col]
    lamps = np.clip(a[..., :3] - 1.2, 0, 2) * al[..., None]; c = a[..., :3] + behind * (1 - al[..., None]) + bloom(lamps, W / 1500) * .8 + bloom(lamps, W / 380) * .8; save(fill(paper(c), there, 14), "works", 80)
