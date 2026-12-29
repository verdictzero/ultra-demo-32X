#!/usr/bin/env python3
"""Intel HEX to flat binary, with a size limit."""
import sys
m = bytearray(); used = set()
for l in open(sys.argv[1]):
    b = bytes.fromhex(l.strip()[1:]); n, a, t = b[0], b[1] << 8 | b[2], b[3]
    if t == 0:
        if len(m) < a + n: m.extend(bytes(a + n - len(m)))
        assert not used & set(range(a, a + n)), 'overlapping code at 0x%x' % a      # e.g. an interrupt handler running into the main code
        used |= set(range(a, a + n)); m[a:a + n] = b[4:4 + n]
assert len(m) <= int(sys.argv[3], 0), "Z80 program too big: %d" % len(m)
open(sys.argv[2], "wb").write(m); print("Z80 image", len(m), "bytes")
