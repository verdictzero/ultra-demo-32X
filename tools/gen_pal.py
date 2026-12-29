#!/usr/bin/env python3
"""Write the base colours as a C table for the SH-2."""
import sys, os
sys.path.insert(0, os.path.dirname(__file__))
from palette import BASE
OUT = sys.argv[1] if len(sys.argv) > 1 else "build"
open(f"{OUT}/basepal.h", "w").write("static const u8 basepal[32][3] = {" + ",".join("{%d,%d,%d}" % tuple(round(v * 255) for v in c) for c in BASE) + "};\n")
