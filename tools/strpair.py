"""Pair our unplaced functions with unclaimed retail functions that reference the same strings.

Large functions rarely match (inlining differs), and fuzzy.py only looks near placed neighbours.
Strings survive both: a function referencing a set of strings no other function references
identifies itself.

Functions Venom changed are paired by the best string overlap instead (Jaccard >= 0.4, mutual best).

Usage: python tools/strpair.py <link name>
Writes config/strpair_<name>.txt: <retail VA> <our size> <retail size> <similarity> <symbol>
  (similarity: code similarity for identical string sets, string overlap for the others)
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
    # Venom changed many large functions (new strings, some removed): pair the rest by the best
    # string overlap (Jaccard), when each side is the other's best choice.
    done_r = {r[0] for r in rows}
    done_o = {r[4] for r in rows}
    inv = collections.defaultdict(set)
    for a, s in os_.items():
        if osym[a][1] not in done_o:
            for t in s:
                inv[t].add(a)
    def best_ours(ra):
        s = rs[ra]
        cand = collections.Counter()
        for t in s:
            for a in inv.get(t, ()):
                cand[a] += 1
        best, bj = None, 0.0
        for a, k in cand.items():
            j = k / float(len(s | os_[a]))
            if j > bj:
                best, bj = a, j
        return best, bj
    rinv = collections.defaultdict(set)
    for a, s in rs.items():
        if a not in done_r:
            for t in s:
                rinv[t].add(a)
    def best_retail(oa):
        s = os_[oa]
        cand = collections.Counter()
        for t in s:
            for a in rinv.get(t, ()):
                cand[a] += 1
        best, bj = None, 0.0
        for a, k in cand.items():
            j = k / float(len(s | rs[a]))
            if j > bj:
                best, bj = a, j
        return best, bj
    for ra in rs:
        if ra in done_r or len(rs[ra]) < 2:
            continue
        oa, j = best_ours(ra)
        if oa is None or j < 0.4 or best_retail(oa)[0] != ra:
            continue
        n, sym = osym[oa]
        rows.append((ra, n, rsize[ra], j, sym))
    rows.sort()
    with open(os.path.join(ROOT, "config", "strpair_%s.txt" % name), "w", newline="\n") as f:
        for ra, n, rn, r, sym in rows:
            f.write("%08x %6d %6d %.3f %s\n" % (ra, n, rn, r, sym))
    print("paired %d functions (%d bytes retail)" % (len(rows), sum(r[2] for r in rows)))


if __name__ == "__main__":
    main()
