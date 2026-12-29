#!/usr/bin/env python3
"""Generate the ULTRA DEMO 32X world: a seamless 1024 x 1024 m torus.

Outputs (build/):
  world0.bin  1024x1024 cells, 1 m    big-endian words: height(10) | water(1) | colour(5)
  world1.bin   512x512  cells, 2 m
  world2.bin   256x256  cells, 4 m    (forest canopy baked into the height)
  objidx.bin  64x64+1 longs, start index of every 16 m sector
  world3.bin   128x128  cells, 8 m    (the whole world, kept in SDRAM)
  objects.bin 4 bytes per object: x, y (1/16 m inside the sector), type, size
  path.bin    closed trail used by the autopilot, 256 points of x, y in 1/64 m
  world.png   preview
Height unit is 1/16 m, range 0..64 m.
"""
import sys, os
import numpy as np
from PIL import Image

N = 1024
OUT = sys.argv[1] if len(sys.argv) > 1 else "build"
rng = np.random.default_rng(32)

# palette bases (see tools/palette.py)
G, M, D, R, W, F = 1, 7, 11, 15, 19, 22
WATERBIT = 32
# object types (see src/shared/world.h)
OAK, PINE, SPRUCE, BIRCH, BUSH, ROCK, STONE, DEAD, FERN, FLOWERS, REEDS, LOG = range(12)

fx = np.fft.fftfreq(N) * N
FX, FY = np.meshgrid(fx, fx)
FR = np.hypot(FX, FY)

def noise(lo, hi, beta, seed):
    """Periodic band-limited noise (lo..hi cycles per map), unit variance."""
    r = np.random.default_rng(seed)
    s = np.fft.fft2(r.standard_normal((N, N)))
    f = np.where((FR >= lo) & (FR <= hi), 1.0 / np.maximum(FR, 1) ** beta, 0)
    n = np.fft.ifft2(s * f).real
    return (n - n.mean()) / n.std()

def blur(a, sigma):
    k = np.exp(-2 * (np.pi * sigma / N) ** 2 * FR ** 2)
    return np.fft.ifft2(np.fft.fft2(a) * k).real

def smooth(a, lo, hi):
    t = np.clip((a - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)

X, Y = np.meshgrid(np.arange(N), np.arange(N))

# ---- relief -------------------------------------------------------------
broad = noise(1, 5, 1.2, 1)
hills = noise(4, 22, 1.7, 2)
rough = noise(16, 120, 1.5, 3)
ridge = 1 - np.abs(noise(2, 9, 1.3, 4))
h = 21 + 7.5 * broad + 4.0 * hills
mount = smooth(broad + 0.5 * ridge, 0.9, 2.1)
h += mount * (12 + 6 * ridge + 2.0 * rough)
h += 0.42 * rough

# flatten the meadows
meadow_n = noise(2, 9, 1.0, 5)
meadow = smooth(meadow_n - 0.8 * mount, 0.15, 0.75)
h = h * (1 - 0.75 * meadow) + blur(h, 22) * 0.75 * meadow

# ---- river: a closed curve that wraps the torus once ----------------------
t = np.arange(N)
def periodic(seed, lo, hi, amp):
    r = np.random.default_rng(seed); k = np.arange(lo, hi)
    ph = r.uniform(0, 2 * np.pi, len(k)); a = r.normal(size=len(k)) / k
    v = (a[:, None] * np.cos(2 * np.pi * k[:, None] * t / N + ph[:, None])).sum(0)
    return amp * v / np.abs(v).max()
river_x = 330 + periodic(7, 1, 9, 150)
width = 5.0 + periodic(8, 2, 9, 2.2)
slope_len = np.hypot(1, np.gradient(river_x))
dist_r = np.abs((X - river_x[Y] + N / 2) % N - N / 2) / slope_len[Y]
LEVEL = 13.0
bank = smooth(dist_r, 5, 58)
h = np.minimum(h, LEVEL + 0.8 + (h - LEVEL) * bank + 0.0 * h) * (bank < 1) + h * (bank >= 1)
h = np.where(dist_r < width[Y] + 3, np.minimum(h, LEVEL - 1.6 + 0.62 * np.maximum(dist_r - width[Y] * 0.4, 0)), h)

# ---- lake -----------------------------------------------------------------
def tor(cx, cy):
    dx = (X - cx + N / 2) % N - N / 2; dy = (Y - cy + N / 2) % N - N / 2
    return np.hypot(dx, dy), np.arctan2(dy, dx)
lx, ly = int(river_x[660]) + 62, 660
rd, ra = tor(lx, ly)
lake_r = 66 + 9 * np.sin(3 * ra + 1) + 6 * np.sin(5 * ra) + 3 * np.sin(9 * ra + 2)
h = np.where(rd < lake_r + 45, h * smooth(rd - lake_r, 0, 45) + (LEVEL + 0.8) * (1 - smooth(rd - lake_r, 0, 45)), h)
h = np.where(rd < lake_r, np.minimum(h, LEVEL - 3 * (1 - smooth(rd / lake_r, .55, 1.02))), h)

# ---- the trail (closed loop, used by the autopilot) -------------------------
wp = np.array([(560, 560), (640, 480), (705, 390), (790, 330), (880, 380), (900, 480), (850, 560),
               (875, 660), (820, 760), (720, 800), (640, 850), (540, 860), (505, 790), (480, 700), (500, 620)], float)
def closed_spline(p, n):
    m = len(p); out = []
    for i in range(n):
        u = i * m / n; j = int(u); f = u - j
        a, b, c, d = p[(j - 1) % m], p[j % m], p[(j + 1) % m], p[(j + 2) % m]
        out.append(.5 * ((2 * b) + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f * f + (3 * b - a - 3 * c + d) * f ** 3))
    return np.array(out)
dense = closed_spline(wp, 6000)
wob = np.stack([periodic(21, 3, 14, 9), periodic(22, 3, 14, 9)], 1)
dense += wob[(np.arange(6000) * N // 6000) % N]
trail = np.full((N, N), 1e9)
for r_ in range(-5, 6):
    for c_ in range(-5, 6):
        px = np.round(dense[:, 0]).astype(int) + c_; py = np.round(dense[:, 1]).astype(int) + r_
        d = np.hypot(px - dense[:, 0], py - dense[:, 1])
        np.minimum.at(trail, (py % N, px % N), d)
tr = 1 - smooth(trail, 1.0, 5.0)
h = np.maximum(h, np.where(trail < 5, LEVEL + 1.0, 0))        # causeway over water
h = h * (1 - tr) + blur(h, 5) * tr
h = np.maximum(h, np.where(trail < 2.5, LEVEL + 0.7, 0))
# arc-length parametrised control points
seg = np.hypot(*np.diff(np.vstack([dense, dense[:1]]), axis=0).T); s = np.concatenate([[0], np.cumsum(seg)])
u = np.linspace(0, s[-1], 256, endpoint=False)
dd = np.vstack([dense, dense[:1]])
path = np.stack([np.interp(u, s, dd[:, 0]), np.interp(u, s, dd[:, 1])], 1)

# ---- landmark: a hill with a stone circle beside the trail ---------------------
cx, cy = 770, 452
cd, ca = tor(cx, cy)
hc = blur(h, 12)[cy, cx] + 3.0
h = h * smooth(cd, 14, 44) + hc * (1 - smooth(cd, 14, 44))

h = blur(h, 0.8)
water = h < LEVEL
hs = np.where(water, LEVEL, h)
h = np.clip(hs, 0, 63.9)
print("height range %.1f..%.1f m, water %.1f%%, trail %.0f m" % (h.min(), h.max(), 100 * water.mean(), s[-1]))

# ---- biomes -----------------------------------------------------------------
gy, gx = np.gradient(np.pad(h, 1, mode="wrap")); gx, gy = gx[1:-1, 1:-1], gy[1:-1, 1:-1]
slope = np.hypot(gx, gy)
forest_n = noise(3, 14, 0.9, 9) - 1.5 * meadow
forest = smooth(forest_n, -0.55, 0.05) * (1 - meadow)
wet = 1 - smooth(h - LEVEL, 0.2, 3.0)
nearwater = blur(water.astype(float), 3)
rocky = np.maximum(smooth(slope, 0.62, 0.95), smooth(h, 46, 54) * 0.8)
forest *= (1 - rocky) * (1 - smooth(cd, 48, 34)) * (1 - water)
clear = trail < 4.0

# ---- ground colour ------------------------------------------------------------
light = np.clip(0.55 - 1.25 * gx - 0.7 * gy + 0.10 * noise(60, 400, .3, 11), 0, 1)   # sun from the north-west side of the map
patch = noise(8, 60, 0.7, 12); fine = noise(150, 512, 0, 13)
v = light + 0.09 * patch + 0.07 * fine
col = G + 1 + np.clip((v * 4), 0, 3.99).astype(int)                      # grass 2..5
mcol = M + 1 + (v + 0.12 * fine > 0.62).astype(int)                      # meadow 8..9
dcol = D + 1 + (v + 0.15 * fine > 0.55).astype(int)                      # earth 12..13
rcol = R + 1 + (v + 0.15 * fine > 0.55).astype(int)                      # rock 16..17
col = np.where(meadow + 0.25 * patch + 0.18 * fine > 0.62, mcol, col)
col = np.where((forest + 0.30 * patch + 0.25 * fine) > 0.95, dcol, col)
col = np.where((trail + 0.6 * fine) < 1.7, dcol, col)
col = np.where((nearwater > 0.12) & (nearwater + .1 * fine > 0.2), dcol, col)
col = np.where(rocky + 0.15 * fine > 0.5, rcol, col)
wcol = W + 1 + (noise(40, 200, .5, 14) > 1.0).astype(int)
col = np.where(water, wcol | WATERBIT, col)

def pack(hm, c): 
    v = (np.clip(np.round(hm * 16), 0, 1023).astype(np.uint16) << 6) | c.astype(np.uint16)
    return v.astype(">u2")
pack(h, col).tofile(f"{OUT}/world0.bin")
h1 = h.reshape(512, 2, 512, 2).mean((1, 3)); c1 = col[::2, ::2]
pack(h1, c1).tofile(f"{OUT}/world1.bin")

# ---- objects ---------------------------------------------------------------------
objs = []   # x, y, type, size(0..255; 128 = nominal)
occ = np.zeros((N, N), bool)
def put(x, y, ty, size, clearance=1):
    xi, yi = int(x) % N, int(y) % N
    ys = np.arange(yi - clearance, yi + clearance + 1) % N; xs = np.arange(xi - clearance, xi + clearance + 1) % N
    if occ[np.ix_(ys, xs)].any(): return False
    occ[yi, xi] = True
    objs.append((x % N, y % N, ty, int(np.clip(size, 40, 255)))); return True
for k in range(12):                                                      # stone circle
    a = 2 * np.pi * k / 12
    put(cx + 11 * np.cos(a), cy + 11 * np.sin(a), STONE, 128 + 30 * (k % 3))
put(cx + 0.5, cy + 0.5, STONE, 210)
gx_, gy_ = int(path[14, 0]) + 26, int(path[14, 1]) + 10
kind = noise(3, 12, .8, 15)
cand = rng.permutation(N * N // 9)
for c in cand:                                                          # jittered 3 m grid
    x = (c % (N // 3)) * 3 + rng.uniform(0, 3); y = (c // (N // 3)) * 3 + rng.uniform(0, 3)
    xi, yi = int(x) % N, int(y) % N
    if water[yi, xi]:
        continue
    if clear[yi, xi] or trail[yi, xi] < 3.2 or cd[yi, xi] < 14: continue
    f, r = forest[yi, xi], rng.random()
    if rocky[yi, xi] > .45:
        if r < 0.05: put(x, y, ROCK, rng.normal(128, 40))
        elif r < 0.09: put(x, y, PINE, rng.normal(95, 20), 2)
        continue
    if nearwater[yi, xi] > 0.08:
        if r < 0.40: put(x, y, REEDS, rng.normal(128, 25))
        continue
    if r < f * 0.46:
        k = kind[yi, xi] + 0.03 * (h[yi, xi] - 24) + rng.normal(0, .35)
        ty = SPRUCE if k > 0.9 else PINE if k > 0.25 else OAK if k > -0.7 else BIRCH
        if rng.random() < 0.025: ty = DEAD
        put(x, y, ty, rng.normal(132, 24), 1)
    elif r < f * 0.46 + 0.10 * f: put(x, y, FERN, rng.normal(120, 25))
    elif r < f * 0.58 + 0.004 * f: put(x, y, LOG, rng.normal(120, 15))
    elif r < f * 0.60 + 0.03 * (f > .1) + 0.007: put(x, y, BUSH, rng.normal(125, 30))
    elif meadow[yi, xi] > 0.35 and r < 0.30 and patch[yi, xi] > 0.2: put(x, y, FLOWERS, rng.normal(120, 20))
    elif r > 0.9968: put(x, y, OAK if rng.random() < .7 else BIRCH, rng.normal(165, 25), 3)
    elif r > 0.9945: put(x, y, ROCK, rng.normal(100, 35))
objs.sort(key=lambda o: (int(o[1]) >> 4, int(o[0]) >> 4, o[2]))
idx = np.zeros(64 * 64 + 1, np.int64)
for o in objs: idx[(int(o[1]) >> 4) * 64 + (int(o[0]) >> 4) + 1] += 1
idx = np.cumsum(idx)
np.array(idx, ">u4").tofile(f"{OUT}/objidx.bin")
with open(f"{OUT}/objects.bin", "wb") as fo:
    for x, y, ty, sz in objs: fo.write(bytes((int(x * 16) & 255, int(y * 16) & 255, ty, sz)))
per = np.diff(idx)
print("objects %d (max %d per sector)" % (len(objs), per.max()), {n: sum(o[2] == i for o in objs) for i, n in
      enumerate("oak pine spruce birch bush rock stone dead fern flowers reeds log".split())})

# ---- far level with canopy -----------------------------------------------------------
dens = np.zeros((N, N))
for x, y, ty, sz in objs:
    if ty in (OAK, PINE, SPRUCE, BIRCH): dens[int(y), int(x)] += sz / 128
canopy = np.clip(blur(dens, 2.5) * 11, 0, 1)
h2 = h.reshape(256, 4, 256, 4).mean((1, 3)); can2 = canopy.reshape(256, 4, 256, 4).mean((1, 3))
n2 = np.random.default_rng(5).uniform(-1, 1, (256, 256))
c2 = col[::4, ::4].copy()
fc = F + 1 + np.clip(((light[::4, ::4] + .35 * n2) * 3), 0, 2.99).astype(int)     # foliage 23..25
isf = can2 > 0.30
c2 = np.where(isf, fc, c2)
h2 = h2 + np.where(isf, can2 * (8.0 + 1.6 * n2), 0)
pack(h2, c2).tofile(f"{OUT}/world2.bin")
h3 = h2.reshape(128, 2, 128, 2).swapaxes(1, 2).reshape(128, 128, 4); w = h3.argmax(2)      # keep ridges and tree tops
c3 = np.take_along_axis(c2.reshape(128, 2, 128, 2).swapaxes(1, 2).reshape(128, 128, 4), w[..., None], 2)[..., 0]
pack(.5 * h3.max(2) + .5 * h3.mean(2), c3).tofile(f"{OUT}/world3.bin")
np.array(np.round(path * 64) % 65536, dtype=">u2").tofile(f"{OUT}/path.bin")

# ---- preview ---------------------------------------------------------------------------
sys.path.insert(0, os.path.dirname(__file__))
from palette import BASE
pal = np.array(BASE, float) * 255
img = pal[col & 31]
for x, y, ty, sz in objs:
    if ty < 4: img[int(y), int(x)] = pal[F + 1]
img[(np.round(path[:, 1]) % N).astype(int), (np.round(path[:, 0]) % N).astype(int)] = (255, 60, 60)
Image.fromarray(img.clip(0, 255).astype(np.uint8)).save(f"{OUT}/world.png")
