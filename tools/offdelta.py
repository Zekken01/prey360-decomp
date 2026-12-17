"""Collect displacement changes from near-miss functions.

For every aligned pair of differing instructions that are the same D-form instruction with the same
registers but a different displacement, count (our displacement -> retail displacement).
Usage: python tools/offdelta.py <link name> [min ratio] [symbol filter]
"""
import os, sys, collections, difflib, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, ppcmask
from findcode import map_functions
from match import ROOT, ORIG

name = sys.argv[1]
lo = float(sys.argv[2]) if len(sys.argv) > 2 else 0.85
flt = sys.argv[3] if len(sys.argv) > 3 else ""
link = os.path.join(ROOT, "build", "link")
img = pe.Image(os.path.join(link, name + ".pe"))
ours = {n: (va, sz) for va, sz, n in map_functions(open(os.path.join(link, name + ".map"), encoding="latin1").read(), img)}
orig = pe.Image(ORIG)
D = set(range(32, 56)) | {14}
pairs = collections.Counter()
ex = {}
for line in open(os.path.join(ROOT, "config", "fuzzy_%s.txt" % name)):
    r, a, n, rn, sym = line.split()
    if float(r) < lo or sym not in ours or flt not in sym:
        continue
    va, sz = ours[sym]
    x = img.read(va, int(n)); y = orig.read(int(a, 16), int(rn))
    wx = struct.unpack(">%dI" % (len(x) // 4), x); wy = struct.unpack(">%dI" % (len(y) // 4), y)
    mx = ppcmask.mask_words(x); my = ppcmask.mask_words(y)
    kx = [mx[i:i + 4] for i in range(0, len(mx), 4)]; ky = [my[i:i + 4] for i in range(0, len(my), 4)]
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, kx, ky, autojunk=False).get_opcodes():
        if tag != "replace" or i2 - i1 != j2 - j1:
            continue
        for i, j in zip(range(i1, i2), range(j1, j2)):
            p, q = wx[i], wy[j]
            if p >> 16 == q >> 16 and (p >> 26) in D and (p >> 16) & 31 != 1:  # same op/regs, not stack
                dp, dq = p & 0xFFFF, q & 0xFFFF
                dp -= 0x10000 if dp & 0x8000 else 0
                dq -= 0x10000 if dq & 0x8000 else 0
                pairs[(dp, dq)] += 1
                ex.setdefault((dp, dq), sym)
for (dp, dq), c in sorted(pairs.items(), key=lambda kv: (-kv[1], kv[0])):
    if c >= int(os.environ.get("MINC", "2")):
        print("%5d  0x%04x -> 0x%04x (%+d)  %s" % (c, dp & 0xFFFF, dq & 0xFFFF, dq - dp, ex[(dp, dq)][:70]))
