"""Large struct offsets (built with lis rX,hi + ori/addi, or addis rX,rY,hi + D-form) in near misses.

Pairs our offset with retail's at the same aligned position. Useful for idGameLocal (MBs long).
Usage: python tools/bigoff.py <link name> [min ratio]
"""
import os, sys, collections, difflib, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, ppcmask
from findcode import map_functions
from match import ROOT, ORIG


def offsets(words):
    """Per instruction index: full offset if it completes a hi/lo pair with hi < 0x200."""
    hi, out = {}, {}
    for i, w in enumerate(words):
        op, rd, ra, imm = w >> 26, (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
        s = imm - 0x10000 if imm & 0x8000 else imm
        if op == 15 and 0 < imm < 0x200:              # lis / addis rD,rA,hi
            hi[rd] = imm << 16
        elif op == 24 and rd in hi:                   # ori rA,rS,lo
            out[i] = hi[rd] | imm
        elif (op == 14 or 32 <= op <= 55) and ra in hi:
            out[i] = hi[ra] + s
    return out


name = sys.argv[1]
lo = float(sys.argv[2]) if len(sys.argv) > 2 else 0.85
link = os.path.join(ROOT, "build", "link")
img = pe.Image(os.path.join(link, name + ".pe"))
ours = {n: (va, sz) for va, sz, n in map_functions(open(os.path.join(link, name + ".map"), encoding="latin1").read(), img)}
orig = pe.Image(ORIG)
pairs = collections.Counter(); ex = {}
for line in open(os.path.join(ROOT, "config", "fuzzy_%s.txt" % name)):
    r, a, n, rn, sym = line.split()
    if float(r) < lo or sym not in ours:
        continue
    x = img.read(ours[sym][0], int(n)); y = orig.read(int(a, 16), int(rn))
    wx = struct.unpack(">%dI" % (len(x) // 4), x); wy = struct.unpack(">%dI" % (len(y) // 4), y)
    ox, oy = offsets(wx), offsets(wy)
    mx = ppcmask.mask_words(x); my = ppcmask.mask_words(y)
    kx = [mx[i:i + 4] for i in range(0, len(mx), 4)]; ky = [my[i:i + 4] for i in range(0, len(my), 4)]
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, kx, ky, autojunk=False).get_opcodes():
        if tag in ("equal", "replace") and i2 - i1 == j2 - j1:
            for i, j in zip(range(i1, i2), range(j1, j2)):
                if i in ox and j in oy:
                    pairs[(ox[i], oy[j])] += 1
                    ex.setdefault((ox[i], oy[j]), sym)
for (p, q), c in sorted(pairs.items()):
    print("%8d %8d %+8d %4d  %s" % (p, q, q - p, c, ex[(p, q)][:60]))
