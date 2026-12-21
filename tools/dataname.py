"""Name retail data addresses: where a placed function of ours (EXACT or MASKED) forms a data address
(lis + addi/load/store), the retail function at its address forms the retail address at the same
instruction. Our address is looked up in the link map, so each retail global gets our symbol.

Usage: python tools/dataname.py [name] [retail VA ...]
  with addresses: print the symbol (and offset into it) for each
  without:        write config/dataname_<name>.txt: <retail VA> <votes> <symbol>+<offset>
Reads build/link/<name>.pe/.map and config/match_<name>.txt.
"""
import os, sys, bisect
from collections import defaultdict, Counter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe
from xprop import addresses, ROOT, ORIG


def data_symbols(mp):
    """sorted [(va, name)] of every public symbol in a link map that is not a function."""
    out = []
    for line in mp.splitlines():
        p = line.split()
        if len(p) >= 4 and ":" in p[0] and len(p[2]) == 8:
            try:
                va = int(p[2], 16)
            except ValueError:
                continue
            if p[3] != "f":
                out.append((va, p[1]))
    out.sort()
    return out


def build(name):
    orig = pe.Image(ORIG)
    base = os.path.join(ROOT, "build", "link", name)
    img = pe.Image(base + ".pe")
    mp = open(base + ".map", encoding="latin1").read()
    syms = data_symbols(mp)
    keys = [a for a, _ in syms]
    from findcode import map_functions
    ours = {n: (va, s) for va, s, n in map_functions(mp, img)}
    votes = defaultdict(Counter)
    for line in open(os.path.join(ROOT, "config", "match_%s.txt" % name)):
        p = line.split()
        if len(p) < 4 or p[0] not in ("EXACT", "MASKED"):
            continue
        sym = p[3]
        if sym not in ours:
            continue
        va, size = ours[sym]
        rva = int(p[1], 16)
        a = addresses(img.read(va, size))
        b = addresses(orig.read(rva, size))
        for i, x in a.items():
            y = b.get(i)
            if y is None:
                continue
            k = bisect.bisect_right(keys, x) - 1
            if k < 0 or x - keys[k] > 0x100000:
                continue
            votes[y - (x - keys[k])][syms[k][1]] += 1
    return votes


def main():
    args = sys.argv[1:]
    name = "all"
    if args and not args[0].startswith(("0x", "8")):
        name = args.pop(0)
    votes = build(name)
    if args:
        bases = sorted(votes)
        for s in args:
            a = int(s, 16)
            k = bisect.bisect_right(bases, a) - 1
            if k < 0:
                print("%08x ?" % a)
                continue
            b = bases[k]
            sym, n = votes[b].most_common(1)[0]
            print("%08x %s+0x%x (%d votes, base %08x)" % (a, sym, a - b, n, b))
        return
    out = os.path.join(ROOT, "config", "dataname_%s.txt" % name)
    with open(out, "w") as f:
        for b in sorted(votes):
            sym, n = votes[b].most_common(1)[0]
            f.write("%08x %4d %s\n" % (b, n, sym))
    print("%d retail data symbols -> %s" % (len(votes), out))


if __name__ == "__main__":
    main()
