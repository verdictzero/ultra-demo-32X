#!/usr/bin/env python3
"""Assemble the 4 MB cartridge image from its parts."""
import re, struct, sys, subprocess
sys.path.insert(0, __file__.rsplit("/", 1)[0])
from mars_boot import BOOT
OUT, NAME = sys.argv[1], sys.argv[2]
rom = bytearray(b"\xff" * 0x400000); used = [(0, 0x800, "header")]
off = {m[0]: int(m[1], 16) for m in re.findall(r"#define ROMOFF_(\w+)\s+(0x[0-9A-Fa-f]+)", open("src/shared/romlayout.h").read())}
def put(key, fn):
    d = open(f"{OUT}/{fn}", "rb").read(); a = off[key]; rom[a:a + len(d)] = d; used.append((a, a + len(d), fn)); return len(d)
def p32(a, *v): struct.pack_into(">%dI" % len(v), rom, a, *v)
# 68000 vectors used before the 32X adapter is switched on
p32(0, 0x01000000, *[0x3F0] * 63)
def txt(a, s, n): rom[a:a + n] = s.encode().ljust(n)[:n]
txt(0x100, "SEGA 32X", 16); txt(0x110, "(C)HOMEBREW 2026", 16); txt(0x120, "ULTRA DEMO 32X", 48); txt(0x150, "ULTRA DEMO 32X", 48)
txt(0x180, "GM ULTRA32X-01", 14); txt(0x190, "J6C", 16); p32(0x1A0, 0, 0x3FFFFF, 0xFF0000, 0xFFFFFF); txt(0x1B0, "", 64); txt(0x1F0, "JUE", 16)
# exception jump table: the adapter's own vectors point here
for i in range(1, 64):
    t = 0xFF000C
    if i in (24 + 4,): t = 0xFF0006
    if i in (24 + 2, 24 + 1, 24 + 3, 24 + 5, 24 + 7): t = 0xFF0006
    if i == 24 + 6: t = 0xFF0000
    a = 0x200 + (i - 1) * 6
    if a + 6 <= 0x3C0: struct.pack_into(">HI", rom, a, 0x4EF9, t)
struct.pack_into(">HI", rom, 0x200, 0x4EF9, 0x880800)
sym = {l.split()[2]: int(l.split()[0], 16) for l in open(f"{OUT}/sh2.sym") if len(l.split()) == 3}
n = put("SH2", "sh2.bin"); n = (n + 3) & ~3
txt(0x3C0, "ULTRA DEMO 32X", 16)
p32(0x3D0, 0, off["SH2"], 0, n, sym["_m_start"], sym["_s_start"], sym["_m_vbr"], sym["_s_vbr"])
rom[0x3F0:0x800] = bytes.fromhex(BOOT)
put("M68K", "m68k.bin")
for k, f in (("WORLD0", "world0.bin"), ("WORLD1", "world1.bin"), ("WORLD2", "world2.bin"), ("WORLD3", "world3.bin"), ("OBJIDX", "objidx.bin"), ("OBJECTS", "objects.bin"),
             ("SPR_ROM", "spr_rom.bin"), ("SPR_RAM", "spr_ram.bin"), ("DETAIL", "detail.bin"), ("PATH", "path.bin"), ("PWM", "pwm_snd.bin")): put(k, f)
used.sort()
for (a, b, x), (c, d, y) in zip(used, used[1:]): assert b <= c, f"{x} overlaps {y}"
assert used[-1][1] <= len(rom)
struct.pack_into(">H", rom, 0x18E, sum(struct.unpack(">%dH" % ((len(rom) - 0x200) // 2), rom[0x200:])) & 0xffff)
open(f"{NAME}.32x", "wb").write(rom)
# A blank data track: emulators use the .cue to attach a Sega CD; the ROM ignores the disc.
open(f"{NAME}.bin", "wb").write(b"".join(b"\x00" + b"\xff" * 10 + b"\x00" + bytes([((s + 150) // 4500 // 10) << 4 | (s + 150) // 4500 % 10, ((s + 150) // 75 % 60 // 10) << 4 | (s + 150) // 75 % 60 % 10, ((s + 150) % 75 // 10) << 4 | (s + 150) % 75 % 10, 1]) + bytes(2336) for s in range(300)))
open(f"{NAME}.cue", "w").write(f'FILE "{NAME.rsplit("/", 1)[-1]}.bin" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n')
print("ROM ok: %d KB of 4096 KB used, SH-2 image %d bytes" % (sum(b - a for a, b, _ in used) // 1024, n))
