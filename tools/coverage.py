"""How much of the retail .text is accounted for, and what the rest is.

A retail function is accounted for when one of our functions is placed there (EXACT/MASKED in
config/match_<name>.txt) or it is XDK library code (config/libmatch.txt). The rest is split by
whether one of our functions is paired with it (config/xprop_, fuzzy_, strpair_<name>.txt, and pairs.txt,
which is written by hand: a near miss to finish) or not (Venom code with no source yet, or code we have not identified).

Usage: python tools/coverage.py [name]
Writes config/coverage_<name>.txt: <retail VA> <size> <class> <our symbol or ->
  class: OURS, LIB, PAIRED (unplaced, a function of ours is paired), UNKNOWN
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe
from fuzzy import retail_functions
from match import ROOT, ORIG


def main():
    name = sys.argv[1] if len(sys.argv) > 1 else "all"
    rf = dict(retail_functions(pe.Image(ORIG)))
    cls, who = {}, {}
    for l in open(os.path.join(ROOT, "config", "libmatch.txt")):
        p = l.split(None, 3)
        if p and int(p[0], 16) in rf:
            cls[int(p[0], 16)], who[int(p[0], 16)] = "LIB", p[2]
    placed = set()
    for l in open(os.path.join(ROOT, "config", "match_%s.txt" % name)):
        s, va, n, sym = l.split(None, 3)
        if s in ("EXACT", "MASKED"):
            placed.add(sym.strip())
            if int(va, 16) in rf:
                cls[int(va, 16)], who[int(va, 16)] = "OURS", sym.strip()
    for fn, col in (("xprop_%s.txt", (0, 4)), ("fuzzy_%s.txt", (1, 4)), ("strpair_%s.txt", (0, 4)), ("pairs.txt", (0, 1))):
        p = os.path.join(ROOT, "config", fn % name if "%" in fn else fn)
        if not os.path.exists(p):
            continue
        for l in open(p):
            f = l.split(None, 4)
            a, sym = int(f[col[0]], 16), f[col[1]].strip()
            if a in rf and a not in cls and sym not in placed:
                cls[a], who[a] = "PAIRED", sym
    total = sum(rf.values())
    sums = {}
    with open(os.path.join(ROOT, "config", "coverage_%s.txt" % name), "w", newline="\n") as f:
        for a in sorted(rf):
            c = cls.get(a, "UNKNOWN")
            n, b = sums.get(c, (0, 0))
            sums[c] = (n + 1, b + rf[a])
            f.write("%08x %6d %-7s %s\n" % (a, rf[a], c, who.get(a, "-")))
    print("retail .text: %d functions, %d bytes" % (len(rf), total))
    for c in ("OURS", "LIB", "PAIRED", "UNKNOWN"):
        n, b = sums.get(c, (0, 0))
        print("%-7s %5d functions %8d bytes %5.1f%%" % (c, n, b, 100.0 * b / total))


if __name__ == "__main__":
    main()
