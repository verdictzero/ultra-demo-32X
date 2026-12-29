#!/usr/bin/env python3
"""Procedural billboards for the SH-2 renderer.

Textures are column-major, one 16-bit word per *pair* of horizontal pixels, so
the renderer writes two pixels per store.  Mip 0 stays in cartridge ROM (it is
only used magnified, where the cache hides the slow bus); mips 1..3 live in
SDRAM.  Outputs spr_rom.bin, spr_ram.bin, sprites_gen.c, sprites.png
"""
import sys, math, os
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
from palette import BASE
OUT = sys.argv[1] if len(sys.argv) > 1 else "build"
G, M, D, R, W, F, F2 = 1, 7, 11, 15, 19, 22, 27
RAMP = {"F": (22, 5), "P": (1, 4), "L": (26, 3), "D": (11, 4), "R": (15, 4), "G": (2, 5), "M": (7, 4), "B": (15, 4),
        "red": (29, 1), "yel": (30, 1), "whi": (31, 1), "deer": (12, 3)}
MATS = list(RAMP)

class Canvas:
    def __init__(s, w, h, seed):
        s.w, s.h = w, h
        s.a = np.zeros((h, w), bool); s.m = np.zeros((h, w), int); s.v = np.zeros((h, w))
        s.z = np.full((h, w), -1e9); s.r = np.random.default_rng(seed)
        s.Y, s.X = np.mgrid[0:h, 0:w].astype(float)
    def put(s, mask, mat, shade, z=0):
        k = mask & (np.broadcast_to(z, mask.shape) >= s.z)
        s.a[k] = True; s.m[k] = MATS.index(mat); s.v[k] = np.broadcast_to(shade, mask.shape)[k]; s.z[k] = np.broadcast_to(z, mask.shape)[k]
    def limb(s, x0, y0, x1, y1, r0, r1, mat="D", base=.45, z=0, tex=.18):
        dx, dy = x1 - x0, y1 - y0; L2 = dx * dx + dy * dy + 1e-6
        t = np.clip(((s.X - x0) * dx + (s.Y - y0) * dy) / L2, 0, 1)
        px, py = s.X - (x0 + t * dx), s.Y - (y0 + t * dy); r = r0 + (r1 - r0) * t
        d = np.hypot(px, py); m = d <= np.maximum(r, .55)
        lit = base - .42 * px / np.maximum(r, .6) + tex * s.r.standard_normal(s.a.shape)
        s.put(m, mat, lit, z)
    def leafball(s, cx, cy, r, mat="F", z=0, dens=.9, gain=.5, bias=.42, squash=.8, grain=.2):
        dx, dy = (s.X - cx) / r, (s.Y - cy) / (r * squash); d = np.hypot(dx, dy)
        edge = d + .32 * s.r.standard_normal(s.a.shape) * (d > .55)
        m = (edge < 1) & (s.r.random(s.a.shape) < dens)
        lit = bias - gain * (.55 * dx + .85 * dy) * np.clip(d + .15, 0, 1) + grain * s.r.standard_normal(s.a.shape)
        s.put(m, mat, lit, z - 3 * d * d)
    def branch(s, x, y, ang, ln, rad, depth, mat="D", tips=None, spread=.55, base=.45):
        x1, y1 = x + ln * math.cos(ang), y - ln * math.sin(ang)
        s.limb(x, y, x1, y1, rad, rad * .68, mat, base, -1)
        if depth == 0:
            if tips is not None: tips.append((x1, y1))
            return
        for k in range(2 + (s.r.random() < .35)):
            s.branch(x1, y1, ang + s.r.uniform(-spread, spread), ln * s.r.uniform(.62, .86), rad * .66, depth - 1, mat, tips, spread, base)

def oak(seed=1):
    c = Canvas(128, 144, seed); tips = []
    c.limb(64, 143, 63, 92, 6.5, 4.5, z=1); c.limb(60, 143, 63, 134, 9, 5, z=1); c.limb(70, 143, 65, 135, 7, 4, z=1)
    for a in (2.35, 1.9, 1.45, 1.05, .7): c.branch(63, 95, a, 20, 3, 2, tips=tips)
    for i in range(46):
        a = c.r.uniform(0, 2 * math.pi); q = math.sqrt(c.r.random())
        x, y = 64 + 47 * q * math.cos(a), 55 + 40 * q * math.sin(a) * (1 if math.sin(a) < 0 else .72)
        c.leafball(x, y, c.r.uniform(10, 17), z=8 + 6 * (1 - q) - (y - 55) * .05, bias=.5 - (y - 50) * .0058, dens=.86)
    return c
def birch(seed=2):
    c = Canvas(96, 176, seed)
    c.limb(48, 175, 50, 70, 3.6, 2.2, "B", .92, 2, .08); c.limb(50, 72, 53, 16, 2.2, .8, "B", .88, 2, .08)
    for i in range(34):
        y = c.r.integers(40, 172); w = c.r.integers(1, 5)
        k = (np.abs(c.Y - y) < .8) & (np.abs(c.X - 48 - (175 - y) * .02 - c.r.uniform(-2, 2)) < w) & c.a; c.v[k] = .1
    for i in range(58):
        y = c.r.uniform(14, 122); wd = 34 * math.sin(math.pi * min(1, (y + 6) / 135) ** .8) + 5
        x = 50 + c.r.uniform(-1, 1) * wd
        c.leafball(x, y, c.r.uniform(5, 10), "L" if c.r.random() < .55 else "F", z=c.r.uniform(-3, 6), bias=.62 - y * .0022, squash=1.25, dens=.62, gain=.4)
    return c
def pine(seed=3):
    c = Canvas(96, 224, seed)
    c.limb(48, 223, 47, 120, 5, 3.6, z=1, base=.5); c.limb(47, 122, 50, 40, 3.6, 1.6, z=1, base=.62)
    for y, s_ in ((132, 1), (118, -1), (104, 1), (150, -1)): c.limb(48, y, 48 + s_ * 20, y - 9, 1.6, .7, z=0)
    for i in range(30):
        y = c.r.uniform(18, 112); wd = 32 * math.sin(math.pi * (y - 8) / 122) + 6
        x = 48 + c.r.uniform(-1, 1) * wd
        c.leafball(x, y, c.r.uniform(9, 16), "P", z=c.r.uniform(-3, 7), bias=.36 - (y - 60) * .002, squash=.52, dens=.84, gain=.46)
    return c
def spruce(seed=4):
    c = Canvas(96, 224, seed); c.limb(48, 223, 48, 190, 4, 3.4, z=-2)
    for layer in range(26):
        t = layer / 25; y = 10 + 196 * t; wd = 3 + 41 * t ** .82
        for k in range(int(5 + 13 * t)):
            u = c.r.uniform(-1, 1); x = 48 + u * wd; yy = y + abs(u) * 11 * t + c.r.uniform(-3, 3)
            c.leafball(x, yy, 3.4 + 5.2 * t, "P", z=layer * .7 - abs(u) * 3, bias=.30 - .16 * u + .1 * (layer % 3 == 0), squash=.62, dens=.86, gain=.62, grain=.13)
    return c
def dead(seed=5):
    c = Canvas(96, 176, seed); c.limb(48, 175, 47, 100, 5, 3.4, "D", .62)
    for a in (2.2, 1.55, 1.0): c.branch(47, 102, a, 26, 2.8, 4, spread=.6, base=.62)
    return c
def bush(seed=6):
    c = Canvas(80, 52, seed)
    for i in range(24):
        a = c.r.uniform(0, math.pi); q = math.sqrt(c.r.random())
        c.leafball(40 + 29 * q * math.cos(a), 44 - 32 * q * math.sin(a), c.r.uniform(6, 10), "F" if i % 4 else "L", z=6 - 4 * q, bias=.5, dens=.9)
    c.a[50:] &= c.r.random((2, 80)) < .5
    return c
def fern(seed=7):
    c = Canvas(64, 40, seed)
    for a in np.linspace(.35, math.pi - .35, 11):
        ln = c.r.uniform(24, 34); x, y = 32., 39.
        for k in range(22):
            t = k / 21; aa = a + (.9 * t * t * (1 if a < math.pi / 2 else -1)) * -1
            nx, ny = x + ln / 22 * math.cos(aa), y - ln / 22 * math.sin(aa)
            for sgn in (-1, 1):
                w = 6 * math.sin(math.pi * min(1, t + .12)) * .8
                c.limb(nx, ny, nx + sgn * w * abs(math.sin(aa)) + w * .3 * math.cos(aa), ny + w * .35, .6, .5, "F", .45 + .4 * t, t, .12)
            x, y = nx, ny
    return c
def flowers(seed=8):
    c = Canvas(64, 40, seed)
    for i in range(46):
        x = c.r.uniform(4, 60); c.limb(x, 39, x + c.r.uniform(-5, 5), 39 - c.r.uniform(8, 20), .7, .5, "G", c.r.uniform(.3, .9), 0, .05)
    for i in range(26):
        x, y = c.r.uniform(5, 59), c.r.uniform(8, 30); m = ("red", "yel", "whi", "yel")[i % 4]
        c.limb(x, y, x + c.r.uniform(-2, 2), 39, .5, .5, "G", .5, 0, .05)
        c.put(np.hypot(c.X - x, (c.Y - y) * 1.2) < 1.9, m, .5, 3)
    return c
def reeds(seed=9):
    c = Canvas(64, 72, seed)
    for i in range(44):
        x = c.r.uniform(6, 58); ht = c.r.uniform(28, 66); lean = c.r.uniform(-7, 7)
        c.limb(x, 71, x + lean, 71 - ht, .9, .5, "M" if i % 3 else "G", c.r.uniform(.25, .9), i * .01, .06)
        if i % 5 == 0: c.limb(x + lean, 71 - ht, x + lean * 1.1, 71 - ht - 6, 1.6, 1.4, "D", .5, 2, .06)
    return c
def rock(seed=10):
    c = Canvas(72, 48, seed)
    for i in range(9):
        x, y, r = c.r.uniform(20, 52), c.r.uniform(26, 40), c.r.uniform(10, 19)
        dx, dy = (c.X - x) / r, (c.Y - y) / (r * .85); m = np.abs(dx) ** 2.6 + np.abs(dy) ** 2.6 < 1
        f = np.round((-.55 * dx - .75 * dy) * 2.2) / 2.2
        c.put(m, "R", .42 + .42 * f + .07 * c.r.standard_normal(c.a.shape), y)
    moss = c.a & (c.r.random(c.a.shape) < np.clip((22 - c.Y) / 20, 0, .7)); c.m[moss] = MATS.index("F"); c.v[moss] = .7
    return c
def stone(seed=11):
    c = Canvas(48, 112, seed); w = 15 + 3 * np.sin(c.Y * .07) + 2 * np.sin(c.Y * .19 + 1) - 5 * np.clip((26 - c.Y) / 26, 0, 1) ** 2
    cx = 24 + 2 * np.sin(c.Y * .04); u = (c.X - cx) / w; m = (np.abs(u) < 1) & (c.Y > 6 + 5 * u * u + 3 * u)
    n = c.r.standard_normal((28, 12)).repeat(4, 0).repeat(4, 1)
    c.put(m, "R", .52 - .42 * u + .09 * n + .06 * c.r.standard_normal(c.a.shape), 0)
    moss = c.a & (c.r.random(c.a.shape) < np.clip((c.Y - 84) / 34, 0, .7)); c.m[moss] = MATS.index("F"); c.v[moss] = .45
    return c
def log(seed=12):
    c = Canvas(96, 36, seed); c.limb(12, 25, 84, 22, 9.5, 8, "D", .5, 0, .14)
    c.v -= .22 * (c.Y - 24) / 9; e = np.hypot((c.X - 11) / .55, c.Y - 25) < 9.5
    c.put(e, "D", .75 + .18 * np.sin(np.hypot((c.X - 11) / .55, c.Y - 25) * 1.8), 5); c.limb(56, 18, 64, 6, 2.2, 1.4, z=1)
    moss = c.a & (c.Y < 19) & (c.r.random(c.a.shape) < .55); c.m[moss] = MATS.index("F"); c.v[moss] = .7
    return c
def grass(frame, seed, mat):
    c = Canvas(48, 28, seed)
    for i in range(40):
        x = c.r.uniform(5, 43); ht = c.r.uniform(9, 26); lean = c.r.uniform(-7, 7) + (frame - 1) * ht * .16; sh = c.r.uniform(.15, .95)
        c.limb(x, 27, x + lean * .4, 27 - ht * .6, .9, .7, mat, sh, i * .01, .05); c.limb(x + lean * .4, 27 - ht * .6, x + lean, 27 - ht, .7, .5, mat, sh + .12, i * .01, .05)
    return c
def deer(frame, seed=20):
    c = Canvas(72, 72, seed); ph = frame * math.pi / 2; g = "deer"
    for i, (hx, off) in enumerate(((22, 0), (26, math.pi), (47, math.pi * .5), (51, math.pi * 1.5))):
        s_ = math.sin(ph + off) * 7 if frame < 4 else 0; far = i % 2
        c.limb(hx, 42, hx + s_ * .5, 56, 2.7, 1.8, g, .25 if far else .5, -far); c.limb(hx + s_ * .5, 56, hx + s_ - 1, 70, 1.6, 1.2, g, .2 if far else .4, -far)
    c.limb(20, 37, 50, 36, 8, 8.5, g, .62, 2, .1); c.v -= .02 * np.clip(c.Y - 36, 0, 9)
    if frame < 4:
        c.limb(52, 33, 60, 18, 5, 3.4, g, .6, 1, .1); c.limb(60, 17, 68, 20, 3.4, 1.8, g, .62, 3, .08); hx, hy = 60, 14
        for s_ in (-1, 1):
            c.limb(hx, hy, hx - 4 + s_ * 3, hy - 9, .9, .7, "D", .95, 3, .02); c.limb(hx - 4 + s_ * 3, hy - 9, hx + 1 + s_ * 4, hy - 13, .8, .6, "D", .95, 3, .02)
    else:
        c.limb(53, 37, 63, 52, 5, 3.2, g, .55, 1, .1); c.limb(63, 53, 67, 61, 3.2, 1.8, g, .55, 3, .08)
        for s_ in (-1, 1): c.limb(62, 50, 68 + s_ * 2, 42, .9, .7, "D", .95, 3, .02)
    c.put(np.hypot((c.X - 12) / 1.0, (c.Y - 34) / 1.6) < 2.6, "whi", .5, 4)
    return c

BAY = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 - .47
def quant(a, m, v):
    h, w = a.shape; b = np.tile(BAY, (h // 4 + 1, w // 4 + 1))[:h, :w]
    base = np.array([RAMP[k][0] for k in MATS])[m]; n = np.array([RAMP[k][1] for k in MATS])[m]
    q = base + np.clip(np.floor(np.clip(v, 0, .999) * n + b * .55), 0, n - 1).astype(int)
    return np.where(a, q, 0)
def half(a, m, v):
    h, w = a.shape; h -= h & 1; w -= w & 1
    A = a[:h, :w].reshape(h // 2, 2, w // 2, 2).swapaxes(1, 2).reshape(h // 2, w // 2, 4)
    Mm = m[:h, :w].reshape(h // 2, 2, w // 2, 2).swapaxes(1, 2).reshape(h // 2, w // 2, 4)
    V = v[:h, :w].reshape(h // 2, 2, w // 2, 2).swapaxes(1, 2).reshape(h // 2, w // 2, 4)
    n = A.sum(2); na = n >= 2
    nv = np.where(n > 0, (V * A).sum(2) / np.maximum(n, 1), 0)
    cnt = np.stack([((Mm == k) & A).sum(2) for k in range(len(MATS))], 2); cnt = cnt + np.array([.1 if k in ("red", "yel", "whi") else 0 for k in MATS])
    return na, cnt.argmax(2), nv

# name, canvas, world height in m
SPR = [("OAK", oak(), 9.5), ("PINE", pine(), 15), ("SPRUCE", spruce(), 14.5), ("BIRCH", birch(), 11.5), ("BUSH", bush(), 1.9), ("ROCK", rock(), 1.5),
       ("STONE", stone(), 3.4), ("DEAD", dead(), 9), ("FERN", fern(), .9), ("FLOWERS", flowers(), .75), ("REEDS", reeds(), 2.0), ("LOG", log(), 1.0),
       ("GRASS0", grass(0, 30, "G"), .55), ("GRASS1", grass(1, 30, "G"), .55), ("GRASS2", grass(2, 30, "G"), .55),
       ("HAY0", grass(0, 31, "M"), .7), ("HAY1", grass(1, 31, "M"), .7), ("HAY2", grass(2, 31, "M"), .7),
       ("DEER0", deer(0), 1.7), ("DEER1", deer(1), 1.7), ("DEER2", deer(2), 1.7), ("DEER3", deer(3), 1.7), ("DEER4", deer(4), 1.7)]
rom, ram = bytearray(), bytearray(); rows = []; sheet = []
def emit(buf, idx):
    """[cols][h] words preceded by a (first,last+1) byte pair per column; returns offset"""
    while len(buf) & 15: buf.append(0)
    off = len(buf); h, w = idx.shape; cols = w // 2
    hdr = bytearray()
    for x in range(cols):
        r = np.nonzero(idx[:, 2 * x] | idx[:, 2 * x + 1])[0]
        hdr += bytes((r[0], r[-1] + 1)) if len(r) else b"\0\0"
    while len(hdr) & 15: hdr.append(0)
    buf += hdr
    for x in range(cols): buf += np.stack([idx[:, 2 * x], idx[:, 2 * x + 1]], 1).astype(np.uint8).tobytes()
    return off, len(hdr), cols, h
for name, c, hm in SPR:
    a, m, v = c.a, c.m, c.v; mips = []
    for k in range(4):
        q = quant(a, m, v); w = q.shape[1] & ~1; q = q[:, :w]
        if k and q.shape[1] % 2: q = q[:, :-1]
        mips.append(("rom" if k == 0 else "ram", *emit(rom if k == 0 else ram, q)))
        sheet.append((k, q)); a, m, v = half(a, m, v)
    wm = hm * c.w / c.h
    rows.append((name, wm, hm, mips))
open(f"{OUT}/spr_rom.bin", "wb").write(rom); open(f"{OUT}/spr_ram.bin", "wb").write(ram)
with open(f"{OUT}/sprites_gen.c", "w") as f:
    f.write('/* generated by tools/gen_sprites.py */\n#include "sprites.h"\n')
    f.write("const SprDef spr_defs[%d] = {\n" % len(rows))
    for name, wm, hm, mips in rows:
        f.write("  { %d, %d, {" % (round(wm * 1024), round(hm * 1024)))
        for where, off, hl, cols, h in mips:
            base = "SPR_ROM" if where == "rom" else "SPR_RAM"
            f.write(" { %s + %d, (const u16 *)(%s + %d), %d, %d }," % (base, off, base, off + hl, cols, h))
        f.write(" } }, /* %s */\n" % name)
    f.write("};\n")
with open(f"{OUT}/sprites_ids.h", "w") as f:
    for i, r in enumerate(rows): f.write("#define SPR_%s %d\n" % (r[0], i))
    f.write("#define SPR_COUNT %d\n#define SPR_RAM_SIZE %d\n" % (len(rows), len(ram)))
print("sprites: ROM %d bytes, SDRAM %d bytes" % (len(rom), len(ram)))
pal = (np.array(BASE) * 255).astype(np.uint8); pal[0] = (150, 180, 215)
W_ = 1180; img = np.zeros((760, W_, 3), np.uint8); img[:] = pal[0]; x = y = rowh = 0
for k, q in sheet:
    if k > 1: continue
    h, w = q.shape
    if x + w + 6 > W_: x = 0; y += rowh + 6; rowh = 0
    if y + h > 760: break
    img[y:y + h, x:x + w] = pal[q]; x += w + 6; rowh = max(rowh, h)
Image.fromarray(img).save(f"{OUT}/sprites.png")
