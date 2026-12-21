"""Diff one of our functions against retail with the instruction streams aligned, so an inserted or
missing instruction does not shift everything after it.

Usage: python tools/aligndiff.py <link name> <symbol> <retail VA>
Registers are kept; addresses are masked.
"""
import os, sys, re, difflib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe
from findcode import map_functions
from cmp import dis, retail_len
from match import ROOT, ORIG


def norm(l):  # shape only: registers and addresses dropped
    return re.sub(r"0x[0-9a-f]{6,}|\br\d+\b|\bf\d+\b", "_", l)


def main():
    name, sym, va = sys.argv[1], sys.argv[2], int(sys.argv[3], 16)
    p = os.path.join(ROOT, "build", "link", name)
    img = pe.Image(p + ".pe")
    f = [x for x in map_functions(open(p + ".map", encoding="latin1").read(), img) if x[2] == sym][0]
    code = img.read(f[0], f[1])
    orig = pe.Image(ORIG)
    r = orig.read(va, retail_len(orig, va, len(code)))
    a, b = dis(code, f[0]), dis(r, va)
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, [norm(x) for x in a], [norm(x) for x in b], False).get_opcodes():
        if tag != "equal":
            print("%s @%04x" % (tag, 4 * j1))
            for x in a[i1:i2]:
                print("   ours   " + x)
            for x in b[j1:j2]:
                print("   retail " + x)


if __name__ == "__main__":
    main()
