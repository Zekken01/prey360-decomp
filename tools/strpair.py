"""Pair our unplaced functions with unclaimed retail functions that reference the same strings.

Large functions rarely match (inlining differs), and fuzzy.py only looks near placed neighbours.
Strings survive both: a function referencing a set of strings no other function references
identifies itself.

Usage: python tools/strpair.py <link name>
Writes config/strpair_<name>.txt: <retail VA> <our size> <retail size> <similarity> <symbol>
"""
import os, sys, collections, difflib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, rdis, ppcmask
from match import ROOT, ORIG
from fuzzy import retail_functions
from findcode import map_functions


def sigs(img, funcs):
    out = {}
    for a, n in funcs:
        refs = rdis.string_refs(img.read(a, n), a)
        s = frozenset(t for _, t in refs if len(t) >= 4)
        if s:
            out[a] = s
    return out


def main():
    name = sys.argv[1]
    rimg = pe.Image(ORIG)
    oimg = pe.Image(os.path.join(ROOT, "build", "link", name + ".pe"))
    mp = open(os.path.join(ROOT, "build", "link", name + ".map"), encoding="latin1").read()
    claimed = set()
    status = {}
    for l in open(os.path.join(ROOT, "config", "match_%s.txt" % name)):
        st, va, n, sym = l.split(None, 3)
        status[sym.strip()] = st
        if st != "NONE" and va != "-":
            claimed.add(int(va, 16))
    p = os.path.join(ROOT, "config", "libmatch.txt")
    if os.path.exists(p):
        claimed |= {int(l.split()[0], 16) for l in open(p)}
    rfuncs = [(a, n) for a, n in retail_functions(rimg) if a not in claimed]
    rsize = dict(rfuncs)
    ofuncs = [(va, n, sym) for va, n, sym in map_functions(mp, oimg) if status.get(sym) == "NONE"]
    osym = {va: (n, sym) for va, n, sym in ofuncs}
    # rdis.string_refs reads strings from the retail image; read ours from our image.
    rdis._img = rimg
    rs = sigs(rimg, rfuncs)
    rdis._img = oimg
    os_ = sigs(oimg, [(va, n) for va, n, s in ofuncs])
    rdis._img = rimg
    rby = collections.defaultdict(list)
    for a, s in rs.items():
        rby[s].append(a)
    oby = collections.defaultdict(list)
    for a, s in os_.items():
        oby[s].append(a)
    rows = []
    for s, oas in oby.items():
        ras = rby.get(s)
        if len(oas) == 1 and ras and len(ras) == 1:
            oa, ra = oas[0], ras[0]
            n, sym = osym[oa]
            a = ppcmask.mask_words(oimg.read(oa, n))
            b = ppcmask.mask_words(rimg.read(ra, rsize[ra]))
            wa = [a[i:i + 4] for i in range(0, len(a), 4)]
            wb = [b[i:i + 4] for i in range(0, len(b), 4)]
            r = difflib.SequenceMatcher(None, wa, wb, autojunk=False).ratio() if len(wa) * len(wb) < 4e7 else 0.0
            rows.append((ra, n, rsize[ra], r, sym))
    rows.sort()
    with open(os.path.join(ROOT, "config", "strpair_%s.txt" % name), "w", newline="\n") as f:
        for ra, n, rn, r, sym in rows:
            f.write("%08x %6d %6d %.3f %s\n" % (ra, n, rn, r, sym))
    print("paired %d functions (%d bytes retail)" % (len(rows), sum(r[2] for r in rows)))


if __name__ == "__main__":
    main()
