"""Near-miss functions ranked by how many instructions still differ.

Candidates come from config/xprop_<name>.txt (call graph; first), config/fuzzy_<name>.txt and
config/strpair_<name>.txt. Functions already EXACT or MASKED are left out. For each pair the
masked instruction streams are aligned (difflib) and the words outside equal blocks counted.

Usage: python tools/worklist.py <link name> [max diffs, default 20] [symbol filter]
Writes config/worklist_<name>.txt: <diffs> <our size> <retail size> <retail VA> <symbol>
"""
import os, sys, difflib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, ppcmask
from findcode import map_functions
from fuzzy import retail_functions
from match import ROOT, ORIG, _last_terminator


def words(b):
    return [b[i:i + 4] for i in range(0, len(b) - len(b) % 4, 4)]


def main():
    name = sys.argv[1]
    maxd = int(sys.argv[2]) if len(sys.argv) > 2 else 20
    filt = sys.argv[3] if len(sys.argv) > 3 else ""
    link = os.path.join(ROOT, "build", "link")
    oimg = pe.Image(os.path.join(link, name + ".pe"))
    mp = open(os.path.join(link, name + ".map"), encoding="latin1").read()
    ours = {sym: (va, n) for va, n, sym in map_functions(mp, oimg)}
    rimg = pe.Image(ORIG)
    rsize = dict(retail_functions(rimg))
    pairs = {}
    for fn, col in (("xprop_%s.txt", (0, 4)), ("fuzzy_%s.txt", (1, 4)), ("strpair_%s.txt", (0, 4))):
        p = os.path.join(ROOT, "config", fn % name)
        if not os.path.exists(p):
            continue
        for l in open(p):
            f = l.split(None, 4)
            pairs.setdefault(f[col[1]].strip(), int(f[col[0]], 16))
    placed = set()
    for l in open(os.path.join(ROOT, "config", "match_%s.txt" % name)):
        f = l.split(None, 3)
        if f[0] in ("EXACT", "MASKED"):
            placed.add(f[3].strip())
    rows = []
    for sym, ra in pairs.items():
        if sym in placed:
            continue
        if filt and filt not in sym or sym not in ours or ra not in rsize:
            continue
        va, n = ours[sym]
        code = oimg.read(va, n)
        cut = _last_terminator(code)
        if cut:
            code = code[:cut]
        a = words(ppcmask.mask_words(code))
        b = words(ppcmask.mask_words(rimg.read(ra, rsize[ra])))
        if len(a) * len(b) > 6e6:
            continue
        sm = difflib.SequenceMatcher(None, a, b, autojunk=False)
        same = sum(m.size for m in sm.get_matching_blocks())
        d = max(len(a), len(b)) - same
        if d <= maxd:
            rows.append((d, 4 * len(a), 4 * len(b), ra, sym))
    rows.sort()
    with open(os.path.join(ROOT, "config", "worklist_%s.txt" % name), "w", newline="\n") as f:
        for d, n, rn, ra, sym in rows:
            f.write("%4d %6d %6d %08x %s\n" % (d, n, rn, ra, sym))
    print("%d functions within %d differing instructions" % (len(rows), maxd))


if __name__ == "__main__":
    main()
