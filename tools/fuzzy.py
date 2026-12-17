"""Fuzzy-place functions that tools/match.py could not find.

Usage: python tools/fuzzy.py <link name> [min ratio, default 0.5]
Reads config/match_<name>.txt and the link map. For each unplaced function, looks at
unclaimed retail functions within WINDOW bytes of the retail addresses already found
for the same object file, and picks the most similar one (difflib ratio over masked
instruction words). Writes config/fuzzy_<name>.txt:
    <ratio> <retail VA> <our size> <retail size> <symbol>
"""
import os, sys, struct, difflib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, ppcmask
from findcode import map_functions
from match import ROOT, ORIG

WINDOW = 0x8000
BLR = 0x4E800020


def retail_functions(img):
    """(start, size) of retail functions: .pdata entries plus leaf functions found in the gaps
    (a leaf ends at blr; padding between functions is zero words)."""
    text = img.section(".text")[0]
    base, end = img.image_base + text.rva, img.image_base + text.rva + text.vsize
    pdata = sorted((a, n) for a, n in img.functions() if base <= a < end)
    out = list(pdata)
    bounds = [(base, base)] + [(a, a + n) for a, n in pdata] + [(end, end)]
    for i in range(len(bounds) - 1):
        lo, hi = bounds[i][1], bounds[i + 1][0]
        a = lo
        while a < hi:
            w = img.u32(a)
            if w == 0:
                a += 4
                continue
            s = a
            while a < hi:
                w = img.u32(a)
                a += 4
                if w == BLR and (a >= hi or img.u32(a) == 0 or a % 8 == 0):
                    break
            out.append((s, a - s))
    out.sort()
    return out


def map_objects(mp):
    objs = {}
    for line in mp.splitlines():
        p = line.split()
        if len(p) >= 5 and p[3] == "f" and p[-1].lower().endswith(".obj"):
            objs[p[1]] = p[-1]
    return objs


def words(b):
    return list(struct.unpack(">%dI" % (len(b) // 4), b[:len(b) // 4 * 4]))


_G = {}


def _init(name):
    link = os.path.join(ROOT, "build", "link")
    img = pe.Image(os.path.join(link, name + ".pe"))
    mp = open(os.path.join(link, name + ".map"), encoding="latin1").read()
    _G["img"] = img
    _G["ours"] = {n: (va, sz) for va, sz, n in map_functions(mp, img)}
    _G["objs"] = map_objects(mp)
    rows = [l.split() for l in open(os.path.join(ROOT, "config", "match_%s.txt" % name))]
    placed = {r[3]: int(r[1], 16) for r in rows if r[0] in ("EXACT", "MASKED")}
    orig = pe.Image(ORIG)
    _G["orig"] = orig
    _G["rfuncs"] = retail_functions(orig)
    _G["starts"] = [a for a, n in _G["rfuncs"]]
    _G["claimed"] = set(placed.values())
    anchors = {}
    for sym, va in placed.items():
        anchors.setdefault(_G["objs"].get(sym), []).append(va)
    _G["anchors"] = anchors
    _G["todo"] = [r[3] for r in rows if r[0] == "NONE" and r[3] in _G["ours"]]
    _G["cache"] = {}


def _best(sym):
    import bisect
    img, orig, rfuncs, starts = _G["img"], _G["orig"], _G["rfuncs"], _G["starts"]
    va, sz = _G["ours"][sym]
    code = img.read(va, sz)
    while code.endswith(b"\0\0\0\0"):
        code = code[:-4]
    if len(code) < 16:
        return None
    mine = words(ppcmask.mask_words(code))
    best = (0.0, None, 0)
    seen = set()
    for anc in _G["anchors"].get(_G["objs"].get(sym), []):
        lo = bisect.bisect_left(starts, anc - WINDOW)
        hi = bisect.bisect_right(starts, anc + WINDOW)
        for a, n in rfuncs[lo:hi]:
            if a in seen or a in _G["claimed"] or not (0.5 * len(code) <= n <= 2 * len(code)):
                continue
            seen.add(a)
            theirs = _G["cache"].get(a)
            if theirs is None:
                theirs = _G["cache"][a] = words(ppcmask.mask_words(orig.read(a, n)))
            sm = difflib.SequenceMatcher(None, mine, theirs, autojunk=False)
            if sm.real_quick_ratio() <= best[0] or sm.quick_ratio() <= best[0]:
                continue
            r = sm.ratio()
            if r > best[0]:
                best = (r, a, n)
    if best[1]:
        return (best[0], best[1], len(code), best[2], sym)
    return None


def main():
    import multiprocessing as mpr
    name = sys.argv[1]
    minr = float(sys.argv[2]) if len(sys.argv) > 2 else 0.5
    _init(name)
    todo = _G["todo"]
    jobs = int(os.environ.get("JOBS", str(max(1, (os.cpu_count() or 2) - 1))))
    with mpr.Pool(jobs, _init, (name,)) as pool:
        out = [r for r in pool.imap_unordered(_best, todo, chunksize=16) if r and r[0] >= minr]
    # One retail function per symbol: keep the best claimant.
    out.sort(reverse=True)
    seen, final = set(), []
    for row in out:
        if row[1] not in seen:
            seen.add(row[1])
            final.append(row)
    with open(os.path.join(ROOT, "config", "fuzzy_%s.txt" % name), "w", newline="\n") as f:
        for r, a, n, rn, sym in sorted(final, key=lambda x: x[1]):
            f.write("%.3f %08x %6d %6d %s\n" % (r, a, n, rn, sym))
    print("placed %d of %d unplaced functions (ratio >= %.2f)" % (len(final), len(todo), minr))
    for lim in (0.95, 0.9, 0.8, 0.7, 0.6, 0.5):
        print("  >= %.2f: %d" % (lim, sum(1 for x in final if x[0] >= lim)))


if __name__ == "__main__":
    main()
