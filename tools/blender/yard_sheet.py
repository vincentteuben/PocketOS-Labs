"""From the light in the yard to web/hellyard/yard.webp: yard_sheet.py <layout.json> <yard.npy> <out.webp> [quality] [raw file for a native program]
   The first 64 rows tell for which arena it is: 32 squares, light for a one. The game paints its own table of colours there."""
import sys, os, json, numpy as np, cv2
from scipy import ndimage as nd
from PIL import Image
L = json.load(open(sys.argv[1])); a = np.load(sys.argv[2]); OUT = sys.argv[3]; Q = int(sys.argv[4]) if len(sys.argv) > 4 else 82; W, H = L["wide"], L["high"]; out = np.zeros((H, W, 3), "uint8")
def paper(c):
    c = c * 1.12; c = c * (1 + c * .12) / (1 + c * .55); c = np.clip(c, 0, 1) ** (1 / 2.2); g = c @ np.array([.3, .59, .11]); return np.clip(g[..., None] + (c - g[..., None]) * 1.12, 0, 1)
if a.shape[:2] != (H, W): a = np.stack([cv2.resize(a[..., i], (W, H), interpolation=cv2.INTER_LINEAR if i < 3 else cv2.INTER_NEAREST) for i in range(4)], -1)
c = paper(a[..., :3]); there = (a[..., 3] > .5) & (a[..., :3].sum(-1) > 1e-4); blur = np.stack([cv2.GaussianBlur(c[..., i], (0, 0), 1.0) for i in range(3)], -1)
for *_, left, top, wide, high in L["pieces"]: # Every piece for itself: what nobody sees gets the colour next to it, and all of it a little sharper.
    p, t = c[top:top + high, left:left + wide], there[top:top + high, left:left + wide]
    if not t.any(): continue
    if not t.all(): i = nd.distance_transform_edt(~t, return_distances=False, return_indices=True); p = p[i[0], i[1]]
    b = np.stack([cv2.GaussianBlur(p[..., i], (0, 0), 1.0, borderType=cv2.BORDER_REPLICATE) for i in range(3)], -1); out[top:top + high, left:left + wide] = (np.clip(p + (p - b) * .35, 0, 1) * 255 + .5).astype("uint8")
for i in range(32): out[:64, i * 64:i * 64 + 64] = 255 * (L["layout"] >> i & 1)
Image.fromarray(out).save(OUT, quality=Q, method=6); print(OUT, os.path.getsize(OUT) // 1000, "kB")
if len(sys.argv) > 5: d = np.asarray(Image.open(OUT).convert("RGB")).astype("uint16"); (d[..., 0] >> 3 << 11 | d[..., 1] >> 2 << 5 | d[..., 2] >> 3).astype("<u2").tofile(sys.argv[5])
