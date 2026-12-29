"""Sun, glow, haze and the first stars over the rendered clouds: light to paper. grade(a) -> 0..1 for the screen."""
import numpy as np, math
from sky import SUN, LOW, TOP, sky_light, ease, mix, hexa
def ways(H, W, low=LOW, top=TOP):
    up = top + (low - top) * (np.arange(H) + .5) / H; t = (np.arange(W) + .5) / W * math.tau
    return np.stack([np.sin(t)[None] * np.cos(up)[:, None], np.cos(t)[None] * np.cos(up)[:, None], np.repeat(np.sin(up)[:, None], W, 1)], -1)
def bloom(a, r):
    H, W = a.shape[:2]; y = np.fft.fftfreq(H)[:, None]; x = np.fft.rfftfreq(W)[None]; k = np.exp(-2 * (math.pi * r) ** 2 * (x * x + y * y))
    return np.stack([np.clip(np.fft.irfft2(np.fft.rfft2(a[..., i]) * k, (H, W)), 0, None) for i in range(3)], -1)
def grade(a, far=None):
    H, W = a.shape[:2]; way = ways(H, W); near = np.clip(way @ SUN, 0, 1); up = way[..., 2]
    c = np.clip(a, 0, None)
    haze = sky_light(way) ** 2.2
    c = mix(c, haze, ease(1 - up / .17) * .85)                   # What is far away lies in the evening haze.
    clear = 1 - np.clip(np.abs(a - haze).sum(-1) * 12, 0, 1)     # Where no cloud is.
    rng = np.random.default_rng(4); star = np.zeros((H, W)); n = W // 5
    ys = (rng.random(n) ** 1.0 * H * .62).astype(int); star[ys, rng.integers(0, W, n)] = rng.random(n) ** 4
    c = c + star[..., None] * np.array([.75, .8, 1]) * (clear * np.clip(.75 - near, 0, 1) * ease(up * 3 - .8))[..., None]
    if far is not None:
        c = c * (1 - far[..., 3:]) + far[..., :3]
        lamps = np.clip(far[..., :3] - 1.25, 0, 2) * far[..., 3:]       # Every lamp shines a little in the damp air.
        lamps[H - int(H * .085):] = 0; lamps = lamps * np.array([1, .8, .7]); c = c + bloom(lamps, W / 1300) * 1.6 + bloom(lamps, W / 300) * 1.5
    glow = near ** 30 * .22 + near ** 220 * .5
    c = c + np.array([1, .55, .22]) * glow[..., None]
    if far is None or True:
        disc = ease((near - .99870) / .0004)
        if far is not None: disc = disc * (1 - far[..., 3])
        c = mix(c, np.array([1.6, 1.35, .95]), disc)
    return paper(c)
def paper(c):
    c = c * 1.12; c = c * (1 + c * .12) / (1 + c * .55)          # Bright things keep their colour a little.
    c = np.clip(c, 0, 1) ** (1 / 2.2)
    g = c @ np.array([.3, .59, .11]); return np.clip(g[..., None] + (c - g[..., None]) * 1.18, 0, 1)
if __name__ == "__main__":
    import sys
    from PIL import Image
    sys.argv, out = sys.argv, sys.argv[2]
    Image.fromarray((grade(np.load(sys.argv[1])) * 255).astype("uint8")).save(out)
