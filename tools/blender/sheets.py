"""From baked paint to the sheets of the game: sheets.py <folder> <size> <model> ... For each <model>.npy a <model>.jpg."""
import sys, os, glob, numpy as np, cv2
from scipy import ndimage as nd
from PIL import Image
def paper(a): a = a * 1.12; a = a * (1 + a * .12) / (1 + a * .55); return np.clip(a, 0, 1) ** (1 / 2.2)
def fill(a, there, soft):
    i = nd.distance_transform_edt(~there, return_distances=False, return_indices=True); b = a[i[0], i[1]]; g = np.stack([nd.gaussian_filter(b[..., k], soft) for k in range(3)], -1); d = np.clip((nd.distance_transform_edt(~there) - 3) / 6, 0, 1)[..., None]
    return b * (1 - d) + g * d
def sheet(D, name, size, q=82):
    hero = name in ("wrecker", "hangman", "banshee", "anvil"); q = 74 if hero else 77 if size > 800 else q
    a = np.load(f"{D}/{name}.npy"); c = fill(paper(a[..., :3]) ** (1.16 if hero else 1), a[..., 3] > .5, 5)
    if size < a.shape[0]: c = cv2.resize(c, (size, size), interpolation=cv2.INTER_AREA)
    f = f"{D}/{name}.jpg"; Image.fromarray((np.clip(c, 0, 1) * 255 + .5).astype("uint8")).save(f, quality=q, subsampling=2, optimize=True); print(name, size, os.path.getsize(f) // 1000, "kB")
if __name__ == "__main__":
    for n in sys.argv[3:]: sheet(sys.argv[1], n, int(sys.argv[2]))
