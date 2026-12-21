"""List PAIRED functions that differ from retail only in commutative operand order.

Usage: python tools/commuted.py <link name>
  Reads config/coverage_<name>.txt and compares both links (plain and export-all).
  These are still counted as not matching; the list shows where only register
  allocation order is left.
"""
import os, sys, struct
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pe, ppcmask
from findcode import map_functions
from match import ROOT, ORIG

# X-form ops (primary 31) where rA and rB can be swapped: indexed loads/stores, add, mullw, and, or, xor
XO = {23, 55, 87, 119, 151, 183, 215, 247, 279, 311, 343, 375, 407, 439, 535, 567, 599, 631,
      663, 695, 727, 759, 21, 149, 20, 266, 235, 75, 11}
LOGIC = {28, 444, 316, 124, 284, 476}


def canon(w):
    if w >> 26 != 31:
        return w
    xo = (w >> 1) & 0x3FF
    s, a, b = (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31
    if xo in XO and a and b and a > b:
        return (w & ~0x1FF800) | (b << 16) | (a << 11)
    if xo in LOGIC and s > b:
        return (w & ~0x3E0F800) | (b << 21) | (s << 11)
    return w


def words(code):
    return struct.unpack(">%dI" % (len(code) // 4), code[:len(code) // 4 * 4])


def main():
    name = sys.argv[1]
    orig = pe.Image(ORIG)
    paired = []
    for l in open(os.path.join(ROOT, "config", "coverage_%s.txt" % name)):
        f = l.split()
        if len(f) >= 4 and f[2] == "PAIRED":
            paired.append((int(f[0], 16), int(f[1]), f[3]))
    ours = {}
    for link in (name, name + "_plain"):
        p = os.path.join(ROOT, "build", "link", link)
        img = pe.Image(p + ".pe")
        for va, n, sym in map_functions(open(p + ".map", encoding="latin1").read(), img):
            ours.setdefault(sym, []).append((img, va, n))
    hits = []
    for va, n, sym in paired:
        r = ppcmask.mask_words(orig.read(va, n)).rstrip(b"\0")
        for img, ova, on in ours.get(sym, []):
            o = ppcmask.mask_words(img.read(ova, on)).rstrip(b"\0")
            if len(o) != len(r):
                continue
            a, b = words(o), words(r)
            bad = [i for i in range(len(a)) if a[i] != b[i]]
            if bad and all(canon(a[i]) == canon(b[i]) for i in bad):
                hits.append((n, len(bad), va, sym))
                break
    hits.sort(reverse=True)
    for n, d, va, sym in hits:
        print("%08x %6d bytes %3d swapped  %s" % (va, n, d, sym))
    print("%d functions, %d bytes differ only in operand order" % (len(hits), sum(h[0] for h in hits)))


if __name__ == "__main__":
    main()
