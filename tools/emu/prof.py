#!/usr/bin/env python3
"""Summarise a --prof histogram by symbol: prof.py PROF build/sh2.sym [symbol]"""
import sys, bisect, collections
syms = sorted((int(l.split()[0], 16), l.split()[2]) for l in open(sys.argv[2]) if len(l.split()) == 3 and l.split()[1] in "tT" and not l.split()[2].startswith("L"))
ad = [a for a, _ in syms]; t = [collections.Counter(), collections.Counter()]; tot = [0, 0]
for l in open(sys.argv[1]):
    c, a, n = l.split(); c = int(c); a = int(a, 16); n = int(n); s = syms[bisect.bisect_right(ad, a) - 1][1]; t[c][s] += n; tot[c] += n
for c in (0, 1): print("MS"[c], " ".join("%s:%.1f%%" % (k, 100 * v / tot[c]) for k, v in t[c].most_common(26)))
