"""Place functions through calls and vtables: where a matched function of ours calls X and the
retail function at the matched address calls R at the same instruction, X is at R in retail.
MULTI functions (the same code at several addresses) are also settled by data: the addresses our
placed code forms (lis + addi/load/store) map to the addresses retail forms at the same instruction.
Likewise slot k of a class's vtable (where slot counts differ, the slots before the first and after
the last difference, up to a placed function that disagrees). Repeats until nothing new
is placed.

This resolves MULTI functions (identical code at several retail addresses) and gives retail
addresses for NONE functions called from matched code (a start for decompiling them).

Usage: python tools/xprop.py [name]     (default name: all; reads build/link/<name>.pe and
       <name>_plain.pe with their maps, and config/match_<name>.txt)
Writes config/xprop_<name>.txt: <retail VA> <votes> <old status> <new status> <symbol>
  new status RESOLVED: the code matches at the voted address (EXACT or after masking)
             CALLED:   the voted address is where the retail code calls; the code does not match
             PAIRED:   only a fuzzy.py/strpair.py pair (no call or vtable vote); the code does not match
match.py calls apply() so that config/match_<name>.txt carries resolved functions as EXACT/MASKED.
"""
import os, sys, struct
from collections import defaultdict, Counter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, ppcmask, rtti
from findcode import map_functions
from match import _last_terminator, retail, find_all, link_names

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


def addresses(code):
    """{word index: absolute address} for lis + D-form pairs (addi, loads, stores) in code."""
    hi, out = {}, {}
    for i in range(len(code) // 4):
        w, = struct.unpack_from(">I", code, 4 * i)
        op, rd, ra = w >> 26, (w >> 21) & 31, (w >> 16) & 31
        if op == 15 and ra == 0:
            hi[rd] = (w & 0xFFFF) << 16
            continue
        if op in ppcmask.D_BASE and ra in hi:
            d = w & 0xFFFF
            out[i] = (hi[ra] + (d - 0x10000 if d & 0x8000 else d)) & 0xFFFFFFFF
        if op in (14, 15) or op in ppcmask.LOADS_GPR or op in (7, 8, 12, 13, 24, 25):
            hi.pop(rd if op not in (24, 25) else ra, None)
        elif op == 31:
            hi.pop(rd, None)
            hi.pop(ra, None)
        if w in (0x4E800020, 0x4E800420):  # blr, bctr
            hi.clear()
    return out


def strings(img):
    """{string bytes: address} for NUL-terminated strings in the data sections (unique ones only)."""
    seen = {}
    for sec in img.sections:
        if sec.name not in (".rdata", ".data"):
            continue
        lo = img.image_base + sec.rva
        d = img.read(lo, sec.vsize)
        start = 0
        for part in d.split(b"\0"):
            if len(part) >= 2 and all(32 <= c < 127 or c in (9, 10, 13) for c in part):
                seen[part] = None if part in seen else lo + start
            start += len(part) + 1
    return {k: v for k, v in seen.items() if v is not None}


def string_at(img, a):
    try:
        d = img.read(a, 256)
    except Exception:
        return None
    k = d.find(b"\0")
    if k < 2 or not all(32 <= c < 127 or c in (9, 10, 13) for c in d[:k]):
        return None
    return d[:k]


def pointer_runs(img, ok, minlen=32):
    """[(VA, words)] runs of consecutive data words that all satisfy ok (function pointer tables)."""
    out = []
    for sec in img.sections:
        if sec.name not in (".rdata", ".data"):
            continue
        lo = img.image_base + sec.rva
        b = img.read(lo, min(sec.vsize, 0x400000))
        ws = struct.unpack(">%dI" % (len(b) // 4), b[:len(b) - len(b) % 4])
        i = 0
        while i < len(ws):
            j = i
            while j < len(ws) and ok(ws[j]):
                j += 1
            if j - i >= minlen:
                out.append((lo + 4 * i, ws[i:j]))
            i = j + 1
    return out


def align(ours, theirs, anchor):
    """Pairs (i, j) between two sequences: anchors (i, j) that increase in both, and the positions
    between two anchors whose gaps have the same length."""
    pos = {}
    for j, w in enumerate(theirs):
        pos.setdefault(w, []).append(j)
    cand = []
    for i, w in enumerate(ours):
        a = anchor(w)
        if a is not None and len(pos.get(a, ())) == 1:
            cand.append((i, pos[a][0]))
    # longest chain increasing in j (patience sort)
    import bisect
    tails, prev, idx = [], [None] * len(cand), []
    for k, (i, j) in enumerate(cand):
        t = bisect.bisect_left([cand[x][1] for x in idx], j)
        if t == len(idx):
            idx.append(k)
        else:
            idx[t] = k
        prev[k] = idx[t - 1] if t else None
    chain, k = [], idx[-1] if idx else None
    while k is not None:
        chain.append(cand[k])
        k = prev[k]
    chain.reverse()
    pairs = list(chain)
    for (i1, j1), (i2, j2) in zip(chain, chain[1:]):
        if i2 - i1 == j2 - j1:
            pairs += [(i1 + d, j1 + d) for d in range(1, i2 - i1)]
    return pairs


def _code(img, va, n):
    code = img.read(va, n)
    while code.endswith(b"\0\0\0\0"):
        code = code[:-4]
    return code


def propagate(name, status, at):
    """rows (retail VA, votes, old status, new status, symbol) for functions not EXACT/MASKED."""
    orig = pe.Image(ORIG)
    links = []
    for link in link_names(name):
        base = os.path.join(ROOT, "build", "link", link)
        if os.path.exists(base + ".pe"):
            img = pe.Image(base + ".pe")
            funcs = map_functions(open(base + ".map", encoding="latin1").read(), img)
            links.append((img, funcs, {va: (n, s) for va, n, s in funcs}))
    known = {s: a for s, a in at.items() if status[s] in ("EXACT", "MASKED")}
    # vtable votes (computed once, from what the byte match placed)
    base_votes = defaultdict(Counter)
    theirs_vt = {(c, o): sl for c, o, _, sl in rtti.scan(orig, allow_null=True)}  # empty slots count, as in ours
    for img, funcs, byva in links:
        for c, o, _, sl in rtti.scan(img, allow_null=True):
            rs = theirs_vt.get((c, o))
            if rs is None:
                continue
            if len(rs) == len(sl):
                pairs = list(zip(sl, rs))
            else:
                # Venom added or removed slots somewhere: the slots before the first change and
                # after the last one still line up. Stop where a placed function disagrees.
                pairs = []
                for seq in (list(zip(sl, rs)), list(zip(sl[::-1], rs[::-1]))):
                    for a, b in seq:
                        sym = byva.get(a, (0, None))[1]
                        if sym in known and known[sym] != b:
                            break
                        pairs.append((a, b))
            for a, b in pairs:
                if a and b and a in byva:
                    base_votes[byva[a][1]][b] += 1
    # weak votes: near-miss pairs from fuzzy.py and strpair.py, and the hand-written pairs.txt
    # (the code check decides)
    for fn, col in (("pairs.txt", (0, 1)), ("fuzzy_%s.txt", (1, 4)), ("strpair_%s.txt", (0, 4))):
        p = os.path.join(ROOT, "config", fn % name if "%" in fn else fn)
        if os.path.exists(p):
            for l in open(p):
                f = l.split(None, 4)
                sym = f[col[1]].strip()
                if sym not in known and sym not in base_votes:
                    base_votes[sym][int(f[col[0]], 16)] += 0
    done = set()  # (link index, symbol) already walked
    ddone = set()
    dmap = [defaultdict(Counter) for _ in links]
    raw, masked, tbase = retail()
    # initializer tables: runs of function pointers holding many static initializers
    tables = []
    for img, funcs, byva in links:
        runs = pointer_runs(img, lambda w: w in byva)
        tables.append([r for r in runs if sum(byva[w][1].startswith("??__E") for w in r[1]) > len(r[1]) // 2])
    text = orig.section(".text")[0]
    tlo = orig.image_base + text.rva
    rruns = pointer_runs(orig, lambda w: tlo <= w < tlo + text.vsize)
    tdone = set()
    rstr = strings(orig)
    scache = [{} for _ in links]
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
        # data addresses: what our matched code addresses (globals, constants, vtables) is where the
        # retail code at the same instruction addresses
        for li, (img, funcs, byva) in enumerate(links):
            for va, n, sym in funcs:
                ra = known.get(sym)
                if ra is None or (li, sym) in ddone:
                    continue
                ddone.add((li, sym))
                ours, theirs = img.read(va, n), orig.read(ra, n)
                if ppcmask.mask_words(ours) != ppcmask.mask_words(theirs):
                    continue
                ta = addresses(theirs)
                for i, a in addresses(ours).items():
                    if i in ta:
                        dmap[li][a][ta[i]] += 1
                        if a in byva:  # a function's address (atexit thunks, callbacks)
                            votes[byva[a][1]][ta[i]] += 1
        # the static initializer tables (.CRT$XCU) list initializers in link order on both sides
        placed = set(known.values())
        rtables = [r for r in rruns if sum(w in placed for w in r[1]) > 100]
        for li, (img, funcs, byva) in enumerate(links):
            for _, ours in tables[li]:
                for _, theirs in rtables:
                    for i, j in align(ours, theirs, lambda w: known.get(byva[w][1]) if w in byva else None):
                        key = (li, ours[i], theirs[j])
                        if ours[i] in byva and key not in tdone:
                            tdone.add(key)
                            votes[byva[ours[i]][1]][theirs[j]] += 1
        new = 0
        for img, funcs, byva in links:
            for va, n, sym in funcs:
                if sym in known or sym not in votes:
                    continue
                target, nv = votes[sym].most_common(1)[0]
                full = _code(img, va, n)
                cut = _last_terminator(full)  # leaf functions: the map size can include what follows
                for code in (full, full[:cut] if 8 <= cut < len(full) else None):
                    if not code:
                        continue
                    theirs = orig.read(target, len(code))
                    if code == theirs:
                        resolved[sym] = (target, nv, "EXACT")
                        break
                    if ppcmask.equal_relaxed(code, theirs):
                        resolved[sym] = (target, nv, "MASKED")
                        break
                else:
                    continue
                known[sym] = target
                new += 1
        # identical code at several retail addresses: pick the one whose data addresses agree
        for li, (img, funcs, byva) in enumerate(links):
            dm = {a: c.most_common(1)[0][0] for a, c in dmap[li].items()}
            strcache = scache[li]
            for va, n, sym in funcs:
                if sym in known or status.get(sym) != "MULTI":
                    continue
                full = _code(img, va, n)
                cut = _last_terminator(full)
                for code in (full, full[:cut] if 8 <= cut < len(full) else None):
                    if not code:
                        continue
                    ours = {}
                    for i, a in addresses(code).items():
                        if a in dm:
                            ours[i] = dm[a]
                        else:
                            if a not in strcache:  # a string of ours: the same text in retail
                                t = string_at(img, a)
                                strcache[a] = rstr.get(t) if t else None
                            if strcache[a]:
                                ours[i] = strcache[a]
                    if not ours:
                        break
                    good = []
                    for off in find_all(masked, ppcmask.mask_words(code), 256):
                        ta = addresses(raw[off:off + len(code)])
                        if all(ta.get(i) == a for i, a in ours.items()):
                            good.append(off)
                    if len(good) == 1:
                        target = tbase + good[0]
                        how = "EXACT" if raw[good[0]:good[0] + len(code)] == code else "MASKED"
                        resolved[sym] = (target, len(ours), how)
                        votes[sym][target] += 0
                        known[sym] = target
                        new += 1
                        break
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
            rows.append((target, nv, status.get(sym, "?"), "CALLED" if nv else "PAIRED", sym, None))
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
