"""Cluster near-miss diffs: for fuzzy matches in a ratio band, count the first differing
instruction pair (ours / retail) with registers and immediates kept.

Usage: python tools/diffpat.py <link name> [min ratio] [max ratio]
"""
import os, sys, collections, difflib, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, ppcmask
from cmp import dis
from findcode import map_functions
from match import ROOT, ORIG

name = sys.argv[1]
lo = float(sys.argv[2]) if len(sys.argv) > 2 else 0.9
hi = float(sys.argv[3]) if len(sys.argv) > 3 else 0.9999
link = os.path.join(ROOT, "build", "link")
img = pe.Image(os.path.join(link, name + ".pe"))
ours = {n: (va, sz) for va, sz, n in map_functions(open(os.path.join(link, name + ".map"), encoding="latin1").read(), img)}
orig = pe.Image(ORIG)
pat = collections.Counter()
ex = {}
for line in open(os.path.join(ROOT, "config", "fuzzy_%s.txt" % name)):
    r, a, n, rn, sym = line.split()
    if not (lo <= float(r) <= hi) or sym not in ours:
        continue
    va, sz = ours[sym]
    x = img.read(va, int(n)); y = orig.read(int(a, 16), int(rn))
    mx, my = ppcmask.mask_words(x), ppcmask.mask_words(y)
    wx = [mx[i:i + 4] for i in range(0, len(mx), 4)]
    wy = [my[i:i + 4] for i in range(0, len(my), 4)]
    dx, dy = dis(x, va), dis(y, int(a, 16))
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, wx, wy, autojunk=False).get_opcodes():
        if tag == "equal":
            continue
        key = "%s | %s" % (" ; ".join(dx[i1:min(i2, i1 + 2)]), " ; ".join(dy[j1:min(j2, j1 + 2)]))
        pat[key] += 1
        ex.setdefault(key, sym)
        break
for k, c in pat.most_common(40):
    print("%4d  %-90s %s" % (c, k[:90], ex[k][:60]))
