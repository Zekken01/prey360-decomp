"""Strings that only one side references, for every function paired with retail but not matching.

Venom removed console commands, prints and whole features from id's code and added its own; the
string references show where. A function whose retail version lacks some of our strings usually
has code to put behind #ifndef _XENON; one whose retail version has extra strings has Venom code
to write.

Usage: python tools/strdiff.py <link name> [symbol filter]
Prints, per function (most differences first): retail VA, symbol, then '-' strings only we have
and '+' strings only retail has.
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, rdis
from match import ROOT, ORIG
from findcode import map_functions


def refs(img, va, n):
    """Strings the function addresses at their first byte (a constant load into the middle of a
    string is not a reference to it)."""
    out = set()
    code = img.read(va, n)
    for _, t in rdis.string_refs(code, va, img, starts_only=True):
        if len(t) >= 3:
            out.add(t)
    return out



def main():
    name = sys.argv[1] if len(sys.argv) > 1 else "all"
    flt = sys.argv[2] if len(sys.argv) > 2 else None
    link = os.path.join(ROOT, "build", "link")
    ours = pe.Image(os.path.join(link, name + ".pe"))
    mp = open(os.path.join(link, name + ".map"), encoding="latin1").read()
    retail = pe.Image(ORIG)

    our_funcs = {}
    for va, n, sym in map_functions(mp, ours):
        our_funcs.setdefault(sym, (va, n))

    rows = []
    for line in open(os.path.join(ROOT, "config", "coverage_%s.txt" % name)):
        f = line.split()
        if len(f) < 4 or f[2] != "PAIRED":
            continue
        rva, rn, sym = int(f[0], 16), int(f[1]), f[3]
        if flt and flt not in sym:
            continue
        if sym not in our_funcs:
            continue
        ova, on = our_funcs[sym]
        try:
            r = refs(retail, rva, rn)
            o = refs(ours, ova, on)
        except Exception:
            continue
        only_ours, only_retail = o - r, r - o
        if only_ours or only_retail:
            rows.append((len(only_ours) + len(only_retail), rva, sym, only_ours, only_retail))
    rows.sort(key=lambda x: -x[0])
    for _, rva, sym, oo, orr in rows:
        print("%08x %s" % (rva, sym))
        for t in sorted(oo):
            print("    - %r" % t[:70])
        for t in sorted(orr):
            print("    + %r" % t[:70])
    print("%d functions differ in strings" % len(rows))


if __name__ == "__main__":
    main()
