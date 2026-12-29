#!/usr/bin/env python3
"""Synthesise every sound effect.  RF5C164 wave RAM image (sign-magnitude, 64 KB)
for the Sega CD, and signed 8-bit samples for the 32X PWM mixer."""
import sys, wave
import numpy as np
OUT = sys.argv[1] if len(sys.argv) > 1 else "build"
rng = np.random.default_rng(99)
def band(n, sr, lo, hi, tilt=0.):                       # loopable band-limited noise
    f = np.fft.rfftfreq(n, 1 / sr); s = np.fft.rfft(rng.standard_normal(n)); g = np.where((f >= lo) & (f <= hi), 1., 0.) / np.maximum(f, lo) ** tilt
    x = np.fft.irfft(s * g, n); return x / np.abs(x).max()
def env(n, a, d, sr): t = np.arange(n) / sr; return np.clip(t / a, 0, 1) * np.exp(-np.maximum(t - a, 0) / d)
def tone(freq, sr): return np.sin(2 * np.pi * np.cumsum(freq) / sr)
def rain(sr, n):
    x = .55 * band(n, sr, 500, sr * .49, .15)
    for _ in range(int(n / sr * 260)):                  # individual drops, wrapped
        p = rng.integers(0, n); l = int(sr * .006); d = np.sin(2 * np.pi * rng.uniform(1200, 4200) * np.arange(l) / sr) * np.exp(-np.arange(l) / (sr * .0013)) * rng.uniform(.1, .7); x[(p + np.arange(l)) % n] += d
    return x
def wind(sr, n): x = band(n, sr, 90, 900, .9); t = np.arange(n) / n; return x * (.75 + .25 * np.sin(2 * np.pi * t))
def brook(sr, n):
    x = .3 * band(n, sr, 300, 2600, .5)
    for _ in range(int(n / sr * 34)):
        p = rng.integers(0, n); l = int(sr * rng.uniform(.02, .07)); f0 = rng.uniform(380, 1500); t = np.arange(l) / sr
        x[(p + np.arange(l)) % n] += .45 * np.sin(2 * np.pi * (f0 * t + f0 * 2.2 * t * t)) * np.sin(np.pi * np.arange(l) / l) ** 2
    return x
def thrush(sr, dur):
    n = int(sr * dur); x = np.zeros(n); p = .01
    for f0, f1, l, rep in ((2600, 3300, .07, 2), (3600, 2500, .10, 1), (2900, 2900, .05, 3), (2300, 3500, .11, 1)):
        for _ in range(rep):
            m = int(sr * l); a = int(p * sr); m = min(m, n - a)
            if m <= 0: break
            t = np.arange(m) / m; x[a:a + m] += tone(f0 + (f1 - f0) * t + 120 * np.sin(2 * np.pi * 3 * t), sr) * np.sin(np.pi * t) ** .8; p += l + .018
    return x
def warbler(sr, dur):
    n = int(sr * dur); t = np.arange(n) / sr; f = 4300 + 1100 * np.sin(2 * np.pi * 21 * t) - 900 * t / dur; return tone(f, sr) * np.sin(np.pi * t / dur) ** .6 * (.65 + .35 * np.sign(np.sin(2 * np.pi * 21 * t)))
def cuckoo(sr, dur):
    n = int(sr * dur); t = np.arange(n) / sr; x = np.zeros(n)
    for a, f, l in ((.0, 690, .17), (.27, 552, .24)):
        k = (t >= a) & (t < a + l); u = (t[k] - a) / l; x[k] = (np.sin(2 * np.pi * f * (t[k] - a)) + .18 * np.sin(4 * np.pi * f * (t[k] - a))) * np.sin(np.pi * u) ** .5
    return x
def cricket(sr, n):
    t = np.arange(n) / sr; per = n / sr / 2; u = (t % per) / per; x = np.sin(2 * np.pi * 4300 * t) * (np.sin(2 * np.pi * 31 * t) > -.2) * np.clip(1 - np.abs(u - .28) / .24, 0, 1) ** .7
    return x + .25 * np.sin(2 * np.pi * 5100 * t) * (np.sin(2 * np.pi * 24 * t + 1) > 0) * np.clip(1 - np.abs(u - .75) / .2, 0, 1)
def owl(sr, dur):
    n = int(sr * dur); t = np.arange(n) / sr; x = np.zeros(n)
    for a, l in ((0, .2), (.42, .1), (.56, .38)):
        k = (t >= a) & (t < a + l); u = (t[k] - a) / l; f = 392 * (1 + .03 * np.sin(np.pi * u)) ; x[k] = np.sin(2 * np.pi * f * (t[k] - a)) * np.sin(np.pi * u) ** .6 * (1 + .1 * np.sin(2 * np.pi * 14 * t[k]))
    return x
def thunder(sr, dur):
    n = int(sr * dur); x = band(n, sr, 25, 1700, .75) * env(n, .015, dur * .30, sr) + .9 * band(n, sr, 22, 260, .8) * env(n, .12, dur * .42, sr); t = np.arange(n) / sr
    x *= .62 + .38 * np.interp(t, np.linspace(0, dur, 14), rng.uniform(0, 1.3, 14)); return x * np.clip((dur - t) / .15, 0, 1)
def norm(x, p=.95): return x / np.abs(x).max() * p
def sm(x):
    m = np.clip(np.round(np.abs(x) * 126), 0, 126).astype(np.uint8); return np.where(x >= 0, m | 0x80, m).astype(np.uint8)
SR = 16276                                            # RF5C164 at FD = 0x400
layout = [("RAIN", norm(rain(SR, 12288 - 256), .8), 1, 1), ("WIND", norm(wind(SR // 2, 8192 - 256), .9), 1, 2), ("BROOK", norm(brook(SR, 9216 - 256), .8), 1, 1),
          ("BIRD1", norm(thrush(SR, .60)), 0, 1), ("BIRD2", norm(warbler(SR, .30), .7), 0, 1), ("CUCKOO", norm(cuckoo(SR // 2, .53)), 0, 2), ("CRICKET", norm(cricket(SR, 5632 - 256), .6), 1, 1),
          ("OWL", norm(owl(SR // 2, .96)), 0, 2)]
buf = bytearray(); defs = []
def place(name, x, loop, div):
    global buf
    while len(buf) & 255: buf.append(0x80)
    st = len(buf); d = sm(x).tobytes(); buf += d
    lp = st if loop else len(buf)
    if not loop: buf += b"\x80" * 4                     # park one-shots on silence
    buf += b"\xff" * 16; defs.append((name, st >> 8, lp, 0x400 // div))
for a in layout: place(*a)
left = 65536 - ((len(buf) + 255) & ~255) - 64; place("THUNDER", norm(thunder(SR // 2, left / (SR // 2)), 1.0), 0, 2)
assert len(buf) <= 65536, len(buf); buf += b"\xff" * (65536 - len(buf)); open(f"{OUT}/pcm_wave.bin", "wb").write(buf)
P = 11025; pw = bytearray(); pd = []
def step(seed, lo, hi, dur, crunch):
    n = int(P * dur); x = band(n, P, lo, hi, .4) * env(n, .008, dur * .22, P); k = int(n * .38); y = np.zeros(n); y[k:] = x[:n - k] * .6; x = x + y
    for _ in range(crunch): p = rng.integers(0, int(n * .6)); l = 26; x[p:p + l] += rng.standard_normal(l) * np.exp(-np.arange(l) / 6) * .5
    return norm(x, .9) * np.clip(np.linspace(8, 0, n), 0, 1)
for name, x, loop in (("STEP1", step(1, 200, 2600, .20, 7), 0), ("STEP2", step(2, 260, 3000, .19, 8), 0), ("PATH1", step(3, 90, 1500, .16, 3), 0), ("PATH2", step(4, 110, 1700, .15, 4), 0),
        ("SPLASH", norm(step(5, 300, 4800, .34, 2) + .5 * brook(P, int(P * .34)) * env(int(P * .34), .01, .1, P)), 0), ("LAND", step(6, 40, 700, .26, 6), 0),
        ("THUNDER", norm(thunder(P, 3.2), 1.0), 0), ("RAIN", norm(rain(P, 12000), .7), 1), ("WIND", norm(wind(P, 16000), .8), 1), ("BIRD1", norm(thrush(P, .6)), 0), ("BIRD2", norm(warbler(P, .3), .7), 0), ("CRICKET", norm(cricket(P, 4096), .5), 1)):
    while len(pw) & 3: pw.append(0)
    pd.append((name, len(pw), len(x), loop)); pw += np.clip(np.round(x * 127), -127, 127).astype(np.int8).tobytes()
open(f"{OUT}/pwm_snd.bin", "wb").write(pw)
with open(f"{OUT}/audio_gen.h", "w") as f:
    f.write("/* generated by tools/gen_audio.py */\n#ifdef PCM_TABLE\nstatic const struct { unsigned char st; unsigned short loop, fd; } pcm_tab[] = {\n" + "".join("  { 0x%02x, 0x%04x, 0x%03x }, /* %s */\n" % (b, c, d, a) for a, b, c, d in defs) + "};\n#endif\n")
    for i, d in enumerate(defs): f.write("#define PCM_%s %d\n" % (d[0], i))
    f.write("#ifdef PWM_TABLE\nstatic const struct { int off, len, loop; } pwm_tab[] = {\n" + "".join("  { %d, %d, %d }, /* %s */\n" % (b, c, d, a) for a, b, c, d in pd) + "};\n#endif\n")
    for i, d in enumerate(pd): f.write("#define SND_%s %d\n" % (d[0], i))
print("wave RAM %d used, PWM %d bytes, thunder %.2fs" % (len(buf), len(pw), left / (SR // 2)))
