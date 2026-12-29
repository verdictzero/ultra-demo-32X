#!/usr/bin/env python3
"""Mega Drive / Sega CD side graphics: HUD font, sun, moon, stars, mountains,
fallback clouds, plus the cloud noise fields evolved by the Sega CD's 68000 and
the ground detail texture used by the SH-2s."""
import sys, math
import numpy as np
from PIL import Image
OUT = sys.argv[1] if len(sys.argv) > 1 else "build"
FONT = {' ': "0000000000", '!': "00005F0000", '%': "2313086462", "'": "0005030000", '(': "001C224100", ')': "0041221C00", '*': "14083E0814",
 '+': "08083E0808", ',': "0050300000", '-': "0808080808", '.': "0060600000", '/': "2010080402", '0': "3E5149453E", '1': "00427F4000",
 '2': "4261514946", '3': "2141454B31", '4': "1814127F10", '5': "2745454539", '6': "3C4A494930", '7': "0171090503", '8': "3649494936",
 '9': "064949291E", ':': "0036360000", '<': "0814224100", '=': "1414141414", '>': "0041221408", '?': "0201510906", 'A': "7E1111117E",
 'B': "7F49494936", 'C': "3E41414122", 'D': "7F4141221C", 'E': "7F49494941", 'F': "7F09090901", 'G': "3E4149497A", 'H': "7F0808087F",
 'I': "00417F4100", 'J': "2040413F01", 'K': "7F08142241", 'L': "7F40404040", 'M': "7F020C027F", 'N': "7F0408107F", 'O': "3E4141413E",
 'P': "7F09090906", 'Q': "3E4151215E", 'R': "7F09192946", 'S': "4649494931", 'T': "01017F0101", 'U': "3F4040403F", 'V': "1F2040201F",
 'W': "3F4038403F", 'X': "6314081463", 'Y': "0708700807", 'Z': "6151494543"}
def tiles(img):
    """HxW index array -> list of 32-byte tiles, row-major"""
    h, w = img.shape; o = []
    for y in range(0, h, 8):
        for x in range(0, w, 8):
            t = img[y:y + 8, x:x + 8].astype(int); o.append(bytes((t[:, 0::2] << 4 | t[:, 1::2]).astype(np.uint8).flatten()))
    return o
out = []; defs = {}
def add(name, ts): defs[name] = len(out); out.extend(ts)
add("BLANK", [bytes(32)])
f = []
for c in range(32, 96):                       # ASCII 32..95; 1 = panel, 2 = text, 3 = shadow
    t = np.ones((8, 8), int); g = FONT.get(chr(c), "0000000000"); cols = [int(g[i:i + 2], 16) for i in range(0, 10, 2)]
    for x, v in enumerate(cols):
        for y in range(7):
            if v >> y & 1: t[y + 1 if y < 7 else 7, min(x + 2, 7)] = 3 if t[y + 1, min(x + 2, 7)] == 1 else t[y + 1, min(x + 2, 7)]
    for x, v in enumerate(cols):
        for y in range(7):
            if v >> y & 1: t[y, x + 1] = 2
    f += tiles(t)
add("FONT", f)
b = []
for col in (4, 5):                            # load bars, 0..8 px, two colours
    for n in range(9):
        t = np.ones((8, 8), int); t[1:7, :] = 6; t[1:7, :n] = col; t[1, :n] = 7; b += tiles(t)
add("BAR", b)
rng = np.random.default_rng(7)
def disc(sz, r, glow, seed, moon=False):
    y, x = np.mgrid[0:sz, 0:sz] - (sz - 1) / 2; d = np.hypot(x, y); im = np.zeros((sz, sz), int); n = np.random.default_rng(seed).random((sz, sz))
    if glow: g = np.clip(1 - (d - r) / (sz / 2 - r), 0, 1) ** 1.6; im = np.where(n < g * .9, 1 + (g * 5).astype(int), 0); im = np.where(d > sz / 2 - 1, 0, im)
    im = np.where(d < r + .4, 7, im); im = np.where(d < r - 1.2, 8, im)
    if moon:
        body = d < r + .3; im = np.where(body, 12, 0)
        for cx, cy, cr in ((-4, -3, 4), (3, 2, 3.4), (-1, 6, 2.6), (5, -5, 2.4), (-6, 4, 2)):
            im = np.where(body & (np.hypot(x - cx, y - cy) < cr), 11, im)
        im = np.where(body & (x + y < -9), 13, im); im = np.where(body & (x * .8 + y > 10), 10, im)
    return im
def sprite_tiles(im):                         # column-major cells for a hardware sprite
    h, w = im.shape; o = []
    for x in range(0, w, 8):
        for y in range(0, h, 8): o += tiles(im[y:y + 8, x:x + 8])
    return o
s = disc(48, 10, True, 1); sun = []
for qy in (0, 24):
    for qx in (0, 24): sun += sprite_tiles(s[qy:qy + 24, qx:qx + 24])
add("SUN", sun)                               # four 24x24 sprites
add("MOON", sprite_tiles(disc(32, 13, False, 2, True)))
bird = np.zeros((8, 32), int)
for k, wy in enumerate((-2, 0, 2, 0)):
    for i in range(-3, 4): bird[int(np.clip(round(3 + wy * abs(i) / 3 * -1), 0, 7)), k * 8 + 3 + i] = 14
add("BIRD", tiles(bird))
st = []
for k in range(6):
    t = np.zeros((8, 8), int)
    for _ in range(1 + k % 2): t[rng.integers(0, 8), rng.integers(0, 8)] = 12 + rng.integers(0, 4)
    if k == 5: y, x = 4, 4; t[y, x] = 15; t[y - 1, x] = t[y + 1, x] = t[y, x - 1] = t[y, x + 1] = 13
    st += tiles(t)
add("STAR", st)
# mountains: 512 x 40 strip, two ridges, repeated three times around the horizon
W_ = 512; H_ = 40; xs = np.arange(W_)
def ridge(seed, lo, hi, amp, base):
    r = np.random.default_rng(seed); v = np.zeros(W_)
    for k in range(lo, hi): v += r.normal() / k ** 1.15 * np.cos(2 * np.pi * k * xs / W_ + r.uniform(0, 6.28))
    return base + amp * v / np.abs(v).max()
r1, r2 = ridge(3, 1, 60, 14, 22), ridge(9, 2, 40, 7, 9); m = np.zeros((H_, W_), int)
soft = sum(np.roll(r1, k) for k in range(-5, 6)) / 11; fine = r1 - soft          # spurs fall away diagonally from the peaks
for x in range(W_):
    for y in range(H_):
        a = H_ - 1 - y; dep = r1[x] - a
        if dep > 0:
            xl, xr = int(x - dep * .55) % W_, int(x + dep * .55) % W_
            lit = (soft[(xl + 3) % W_] - soft[xl - 3]) * 1.2 + (fine[(xl + 1) % W_] - fine[xl - 1]) * 1.4 + (fine[(xr + 2) % W_] - fine[xr - 2]) * .5
            snow = dep < (r1[x] - 21) * .75 + 2.2 * fine[xl] + (2 if lit > 0 else 0)
            m[y, x] = (5 if lit > -.15 else 4) if snow else (2 if lit > .1 else 3)
        if a < r2[x]: m[y, x] = 1
mt = tiles(m); uniq = {}; mmap = []; ul = []
for t in mt:
    if t == bytes(32): mmap.append(-1); continue
    if t not in uniq: uniq[t] = len(ul); ul.append(t)
    mmap.append(uniq[t])
add("MTN", ul)
print("static tiles", len(out), "mountain uniques", len(ul)); assert len(out) <= 336
open(f"{OUT}/md_tiles.bin", "wb").write(b"".join(out))

def pnoise(n, lo, hi, beta, seed):
    r = np.random.default_rng(seed); fx = np.fft.fftfreq(n) * n; X, Y = np.meshgrid(fx, fx); fr = np.hypot(X, Y)
    v = np.fft.ifft2(np.fft.fft2(r.standard_normal((n, n))) * np.where((fr >= lo) & (fr <= hi), 1 / np.maximum(fr, 1) ** beta, 0)).real
    return (v - v.mean()) / v.std()
# cloud noise for the Sega CD; bytes stored in stamp/cell order so the update is a linear walk
def stamp_order(a):
    n = a.shape[0]; o = []
    for sy in range(0, n, 16):
        for sx in range(0, n, 16):
            for cx in (0, 8):
                for cy in (0, 8): o.append(a[sy + cy:sy + cy + 8, sx + cx:sx + cx + 8].flatten())
    return np.concatenate(o).astype(np.uint8).tobytes()
def byte(v): return np.clip(np.round(64 + v * 22), 0, 127)
n1 = pnoise(256, 3, 70, 1.75, 41); n2 = .8 * pnoise(256, 4, 80, 1.7, 42) + .45 * pnoise(256, 12, 90, 1.3, 43)
def mip(a): return a.reshape(a.shape[0] // 2, 2, a.shape[0] // 2, 2).mean((1, 3))
def chain(a): return b"".join(stamp_order(byte(v)) for v in (a, mip(a)))      # 256 and 128 square
open(f"{OUT}/cloud_a.bin", "wb").write(chain(n1))
open(f"{OUT}/cloud_b.bin", "wb").write(chain(n2))
# fallback cloud strip for a 32X without the Sega CD: 512 x 120, same perspective
fb = np.zeros((120, 512), int); lv = [(n1 + n2) / 1.4]
for k in range(3): lv.append(mip(lv[-1]))
for y in range(120):
    d = 96 - y
    if d < 5: continue
    z = 96 * 1.0 / d; k = 0 if d > 48 else 1 if d > 24 else 2 if d > 12 else 3; ref = lv[k]
    for x in range(512):
        ang = x / 512 * 2 * math.pi                                     # wrap by walking a circle
        u = (128 + z * 46 * math.cos(ang)) ; v = (128 + z * 46 * math.sin(ang))
        q = ref[int(v / 2 ** k) % ref.shape[0], int(u / 2 ** k) % ref.shape[0]] - .3
        if q > 0: fb[y, x] = 1 + min(14, int(q * 9.5))
ft = tiles(fb); open(f"{OUT}/clouds_fb.bin", "wb").write(b"".join(ft))
# ground detail: 64x64 longs covering 4x4 m.  Low word: signed ramp steps for the two pixels.
# High word: byte offset to a neighbouring map cell, so material borders look ragged, not square.
gd = .75 * pnoise(128, 14, 64, .1, 51) + .65 * pnoise(128, 4, 14, .4, 52)
q = np.where(gd > .8, 1, np.where(gd < -.8, -1, 0)); q = q[:64]
sx = .8 * pnoise(64, 3, 12, .4, 53) + .5 * pnoise(64, 12, 32, 0, 54); sy = .8 * pnoise(64, 3, 12, .4, 55) + .5 * pnoise(64, 12, 32, 0, 56)
g = np.arange(64) % 16 + .5; U, V = np.meshgrid(g, g); U = U + sx * 5.5; V = V + sy * 5.5
off = np.where(U < 0, -2, np.where(U >= 16, 2, 0)) + np.where(V < 0, -256, np.where(V >= 16, 256, 0))
words = ((off.astype(np.int64) << 16) + q[:, 0::2] * 256 + q[:, 1::2]) & 0xffffffff
words.astype(">u4").tofile(f"{OUT}/detail.bin")
with open(f"{OUT}/md_gen.h", "w") as fo:
    fo.write("/* generated by tools/gen_md.py */\n")
    for k, v in defs.items(): fo.write("#define T_%s %d\n" % (k, v))
    fo.write("#define T_COUNT %d\n#define MTN_W 64\n#define MTN_H 5\n" % len(out))
with open(f"{OUT}/md_gen.c", "w") as fo:
    fo.write('/* generated by tools/gen_md.py */\nconst short mtn_map[%d] = {%s};\n' % (len(mmap), ",".join(map(str, mmap))))
pv = np.zeros((300, 520), int); pv[:40, :512] = m * 3; pv[44:164, :512] = fb; pv[170:218, 0:48] = s; pv[170:202, 60:92] = disc(32, 13, False, 2, True)
cl = np.clip((n1 + n2 - .4) * 6, 0, 15)[:128, :256]; pv[170:298, 120:376] = cl
Image.fromarray((pv * 17).astype(np.uint8)).save(f"{OUT}/md.png")
