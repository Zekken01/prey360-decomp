"""Place functions through calls and vtables: where a matched function of ours calls X and the
retail function at the matched address calls R at the same instruction, X is at R in retail.
Likewise slot k of a class's vtable (same slot count on both sides). Repeats until nothing new
is placed.

This resolves MULTI functions (identical code at several retail addresses) and gives retail
addresses for NONE functions called from matched code (a start for decompiling them).

Usage: python tools/xprop.py [name]     (default name: all; reads build/link/<name>.pe and
       <name>_plain.pe with their maps, and config/match_<name>.txt)
Writes config/xprop_<name>.txt: <retail VA> <votes> <old status> <new status> <symbol>
  new status RESOLVED: the code matches at the voted address (EXACT or after masking)
             CALLED:   the voted address is where the retail code calls; the code does not match
match.py calls apply() so that config/match_<name>.txt carries resolved functions as EXACT/MASKED.
"""
import os, sys, struct
from collections import defaultdict, Counter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, ppcmask, rtti
from findcode import map_functions

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ORIG = os.environ.get("PREY360_ORIG") or os.path.join(ROOT, "orig", "default.pe")


def branch_target(word, va):
    """Target of a b/bl at va, or None."""
    if word >> 26 != 18 or word & 2:
        return None
    li = word & 0x03FFFFFC
    if li & 0x02000000:
        li -= 0x04000000
    return (va + li) & 0xFFFFFFFF


def _code(img, va, n):
    code = img.read(va, n)
    while code.endswith(b"\0\0\0\0"):
        code = code[:-4]
    return code


def propagate(name, status, at):
    """rows (retail VA, votes, old status, new status, symbol) for functions not EXACT/MASKED."""
    orig = pe.Image(ORIG)
    links = []
    for link in (name, name + "_plain"):
        base = os.path.join(ROOT, "build", "link", link)
        if os.path.exists(base + ".pe"):
            img = pe.Image(base + ".pe")
            funcs = map_functions(open(base + ".map", encoding="latin1").read(), img)
            links.append((img, funcs, {va: (n, s) for va, n, s in funcs}))
    known = {s: a for s, a in at.items() if status[s] in ("EXACT", "MASKED")}
    # vtable votes do not depend on what is known
    base_votes = defaultdict(Counter)
    theirs_vt = {(c, o): sl for c, o, _, sl in rtti.scan(orig)}
    for img, funcs, byva in links:
        for c, o, _, sl in rtti.scan(img, allow_null=True):
            rs = theirs_vt.get((c, o))
            if rs is None or len(rs) != len(sl):
                continue
            for a, b in zip(sl, rs):
                if a and b and a in byva:
                    base_votes[byva[a][1]][b] += 1
    done = set()  # (link index, symbol) already walked
    votes = defaultdict(Counter, {k: Counter(v) for k, v in base_votes.items()})
    resolved = {}
    while True:
        for li, (img, funcs, byva) in enumerate(links):
            for va, n, sym in funcs:
                ra = known.get(sym)
                if ra is None or (li, sym) in done:
                    continue
                done.add((li, sym))
                ours = img.read(va, n)
                theirs = orig.read(ra, n)
                if ppcmask.mask_words(ours) != ppcmask.mask_words(theirs):
                    continue  # this link's copy is not the one that matched
                for i in range(0, n - 3, 4):
                    w1, = struct.unpack_from(">I", ours, i)
                    w2, = struct.unpack_from(">I", theirs, i)
                    t1, t2 = branch_target(w1, va + i), branch_target(w2, ra + i)
                    if t1 is None or t2 is None or va <= t1 < va + n:
                        continue
                    if t1 in byva:
                        votes[byva[t1][1]][t2] += 1
        new = 0
        for img, funcs, byva in links:
            for va, n, sym in funcs:
                if sym in known or sym not in votes:
                    continue
                target, nv = votes[sym].most_common(1)[0]
                code = _code(img, va, n)
                theirs = orig.read(target, len(code))
                if code == theirs:
                    resolved[sym] = (target, nv, "EXACT")
                elif ppcmask.mask_words(code) == ppcmask.mask_words(theirs):
                    resolved[sym] = (target, nv, "MASKED")
                else:
                    continue
                known[sym] = target
                new += 1
        if not new:
            break
    rows = []
    for sym, cnt in votes.items():
        if status.get(sym) in ("EXACT", "MASKED"):
            continue
        if sym in resolved:
            target, nv, how = resolved[sym]
            rows.append((target, nv, status.get(sym, "?"), "RESOLVED", sym, how))
        else:
            target, nv = cnt.most_common(1)[0]
            rows.append((target, nv, status.get(sym, "?"), "CALLED", sym, None))
    return sorted(rows)


def apply(name):
    """Fold RESOLVED functions into config/match_<name>.txt; write config/xprop_<name>.txt."""
    path = os.path.join(ROOT, "config", "match_%s.txt" % name)
    lines = open(path).read().splitlines()
    status, at = {}, {}
    for line in lines:
        p = line.split(None, 3)
        status[p[3].strip()] = p[0]
        if p[1] != "-":
            at[p[3].strip()] = int(p[1], 16)
    rows = propagate(name, status, at)
    with open(os.path.join(ROOT, "config", "xprop_%s.txt" % name), "w", newline="\n") as f:
        for target, nv, old, new, sym, how in rows:
            f.write("%08x %3d %-6s %-8s %s\n" % (target, nv, old, new, sym))
    res = {r[4]: r for r in rows if r[3] == "RESOLVED"}
    out = []
    for line in lines:
        p = line.split(None, 3)
        sym = p[3].strip()
        if sym in res:
            target, nv, old, new, _, how = res[sym]
            out.append("%-6s %08x %6d %s" % (how, target, int(p[2]), sym))
        else:
            out.append(line)
    rank = {"EXACT": 0, "MASKED": 1, "MULTI": 2, "NONE": 3}
    out.sort(key=lambda l: (rank[l.split()[0]], int(l.split()[1], 16) if l.split()[1] != "-" else 0,
                            l.split(None, 3)[3]))
    open(path, "w", newline="\n").write("\n".join(out) + "\n")
    return rows


def main():
    name = sys.argv[1] if len(sys.argv) > 1 else "all"
    rows = apply(name)
    c = Counter((r[2], r[3]) for r in rows)
    for k in sorted(c):
        print("%-6s -> %-8s %5d" % (k[0], k[1], c[k]))


if __name__ == "__main__":
    main()
