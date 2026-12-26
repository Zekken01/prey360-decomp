"""How much of the retail .text is accounted for, and what the rest is.

A retail function is accounted for when one of our functions is placed there (EXACT/MASKED in
config/match_<name>.txt) or it is XDK library code (config/libmatch.txt). The rest is split by
whether one of our functions is paired with it (config/xprop_, fuzzy_, strpair_<name>.txt, and pairs.txt,
which is written by hand: a near miss to finish) or not (Venom code with no source yet, or code we have not identified).

Usage: python tools/coverage.py [name]
Writes config/coverage_<name>.txt: <retail VA> <size> <class> <our symbol or ->
  class: OURS, LIB, PAIRED (unplaced, a function of ours is paired), UNKNOWN
"""
import bisect, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, ppcmask
from fuzzy import retail_functions
from match import ROOT, ORIG


def parts(img, rf, cls, who):
    """Give the pieces of a function with a try block the class of that function.

    Such a function has two words in front of it (the C++ exception handler and its table), and each of
    its catch blocks is a separate piece of code that returns the address where the function goes on.
    """
    order = sorted(rf)
    words = {a: struct.unpack(">%dI" % (rf[a] // 4), img.read(a, rf[a] // 4 * 4)) for a in order
             if a not in cls and rf[a] <= 32}
    handler = 0x822EDD28    # __CxxFrameHandler
    for a, w in words.items():
        # stwu; lis r3; addi r3: the address to go on at
        if len(w) == 5 and w[1] >> 16 == 0x3C60 and w[2] >> 16 == 0x3863 and w[4] == 0x4E800020:
            to = ((w[1] & 0xFFFF) << 16) + ((w[2] & 0xFFFF) ^ 0x8000) - 0x8000
            i = bisect.bisect_right(order, to) - 1
            parent = order[i]
            if parent in cls and to < parent + rf[parent]:
                cls[a], who[a] = cls[parent], who[parent]
    for i, a in enumerate(order[:-1]):
        w = words.get(a)
        if w and len(w) == 2 and w[0] == handler and order[i + 1] in cls:
            cls[a], who[a] = cls[order[i + 1]], who[order[i + 1]]


def copies(img, rf, cls, who, name, placed):
    """Match up functions whose code occurs more than once, by count.

    /OPT:NOICF keeps every copy of a function, so which name belongs to which copy cannot be told
    from the code. If our link has n unplaced functions with that code, n unidentified retail copies are
    accounted for. Code that loads one constant (the initialisers of file-scope constants in headers)
    must also load the same value.
    """
    from findcode import map_functions
    # A copy may be inlined and dropped in one of our links and present in another.
    bases = [os.path.join(ROOT, "build", "link", name + x) for x in ("_ref", "_plain", "")]
    def key(im, a, n):
        c = im.read(a, n).rstrip(b"\0")
        c += b"\0" * (-len(c) % 4)
        w = struct.unpack_from(">2I", c) if len(c) >= 8 else (0, 0)
        v = None
        if w[0] >> 21 == 0x3D60 >> 5 and w[1] >> 16 == 0xC00B:  # lis r11; lfs f0
            v = im.read(((w[0] & 0xFFFF) << 16) + ((w[1] & 0xFFFF) ^ 0x8000) - 0x8000, 4)
        return ppcmask.mask_words(c), v
    used = set()
    for base in bases:
        if not os.path.exists(base + ".map"):
            continue
        ours = pe.Image(base + ".pe")
        have, seen = {}, set()
        for a, n, s in map_functions(open(base + ".map", encoding="latin1").read(), ours):
            # a static function has a copy per source file
            if s not in used and (s not in placed or s in seen):
                have.setdefault(key(ours, a, n), []).append(s)
            seen.add(s)
        for a in sorted(rf):
            if a not in cls:
                l = have.get(key(img, a, rf[a]))
                if l:
                    s = l.pop()
                    used.add(s)
                    cls[a], who[a] = "OURS", s + " (a copy)"
        # A run of leaf functions that retail_functions() could not cut apart: every piece must be one of
        # ours that is still free.
        for a in sorted(rf):
            if a in cls:
                continue
            code = img.read(a, rf[a])
            cuts = [0] + [i + 4 for i in range(0, rf[a] - 4, 4) if code[i:i + 4] == b"\x4e\x80\0\x20"] + [rf[a]]
            got, i = [], 0
            while i < rf[a]:
                if code[i:i + 4] == b"\0\0\0\0":    # alignment
                    i += 4
                    continue
                for e in reversed([c for c in cuts if c > i]):
                    l = [s for s in have.get(key(img, a + i, e - i), []) if s not in used and s not in got]
                    if l:
                        got.append(l[-1])
                        i = e
                        break
                else:
                    break
            if i >= rf[a] and got:
                used.update(got)
                cls[a], who[a] = "OURS", got[0] + " (and %d more)" % (len(got) - 1)


def main():
    name = sys.argv[1] if len(sys.argv) > 1 else "all"
    rf = dict(retail_functions(pe.Image(ORIG)))
    cls, who, length = {}, {}, {}
    for l in open(os.path.join(ROOT, "config", "libmatch.txt")):
        p = l.split(None, 3)
        if p and int(p[0], 16) in rf:
            cls[int(p[0], 16)], who[int(p[0], 16)] = "LIB", p[2]
            length[int(p[0], 16)] = int(p[1])
    # A leaf function has no .pdata entry, so retail_functions() can cut a run of them in the wrong places:
    # cut again where a placed function starts and ends.
    order = sorted(rf)
    for l in open(os.path.join(ROOT, "config", "match_%s.txt" % name)):
        s, va, n, sym = l.split(None, 3)
        if s not in ("EXACT", "MASKED") or int(n) < 40 or int(va, 16) in rf:
            continue
        va, n = int(va, 16), int(n)
        for cut in (va, va + n):
            i = bisect.bisect_right(order, cut) - 1
            if i >= 0 and order[i] < cut < order[i] + rf[order[i]]:
                rf[cut] = order[i] + rf[order[i]] - cut
                rf[order[i]] = cut - order[i]
                order.insert(i + 1, cut)
    placed = set()
    for l in open(os.path.join(ROOT, "config", "match_%s.txt" % name)):
        s, va, n, sym = l.split(None, 3)
        if s in ("EXACT", "MASKED"):
            placed.add(sym.strip())
            if int(va, 16) in rf:
                cls[int(va, 16)], who[int(va, 16)] = "OURS", sym.strip()
                length[int(va, 16)] = int(n)
    # names found by hand: the pairing by code alone gave these small functions the name of another one with the same code
    p = os.path.join(ROOT, "config", "known.txt")
    for l in open(p) if os.path.exists(p) else ():
        if l[0] != "#":
            va, c, sym = l.split(None, 2)
            if int(va, 16) in rf:
                cls[int(va, 16)], who[int(va, 16)] = c, sym.strip()
                placed.add(sym.strip())
    for fn, col in (("xprop_%s.txt", (0, 4)), ("fuzzy_%s.txt", (1, 4)), ("strpair_%s.txt", (0, 4)), ("pairs.txt", (0, 1))):
        p = os.path.join(ROOT, "config", fn % name if "%" in fn else fn)
        if not os.path.exists(p):
            continue
        for l in open(p):
            f = l.split(None, 4)
            a, sym = int(f[col[0]], 16), f[col[1]].strip()
            if a in rf and a not in cls and sym not in placed:
                cls[a], who[a] = "PAIRED", sym
    # The linker keeps a library's objects, and each object's functions, together: an unidentified run
    # with the same library on both sides is that library's (assembly and duplicated code that
    # libmatch.py cannot tell apart).
    run, before = [], None
    for a in sorted(rf):
        if a not in cls:
            run.append(a)
            continue
        after = who[a] if cls[a] == "LIB" else None
        if run and before and after and before.split(":")[0] == after.split(":")[0]:
            for r in run:
                cls[r] = "LIB"
                who[r] = before if before == after else before.split(":")[0] + ":?"
        run, before = [], after
    img = pe.Image(ORIG)
    # A leaf function has no .pdata entry, so retail_functions() cuts it after every blr: the pieces
    # inside the known length of a placed function are part of it.
    order = sorted(rf)
    for va, n in length.items():
        i = bisect.bisect_right(order, va)
        while va in cls and i < len(order) and order[i] + rf[order[i]] <= va + n + 4:
            if cls.get(order[i], "PAIRED") == "PAIRED":
                cls[order[i]], who[order[i]] = cls[va], who[va]
            i += 1
    # Names that share one place (identical code in our link) are still free for the other copies.
    copies(img, rf, cls, who, name, {who[a] for a in cls if cls[a] == "OURS"})
    parts(img, rf, cls, who)
    # rows cut by hand
    fixed = os.path.join(ROOT, "config", "cuts.txt")
    if os.path.exists(fixed):
        order = sorted(rf)
        rows = [l.rstrip("\n").split(None, 3) for l in open(fixed) if l[0] != "#"]
        free = set()
        for va in (int(r[0], 16) for r in rows):  # cut first, then name
            i = bisect.bisect_right(order, va) - 1
            a = order[i]
            if a in cls or va >= a + rf[a]:
                continue
            free.add(va)
            if a < va:
                rf[va], rf[a] = a + rf[a] - va, va - a
                order.insert(i + 1, va)
        for va, n, c, sym in rows:
            if int(va, 16) in free and c != "UNKNOWN":
                cls[int(va, 16)], who[int(va, 16)] = c, sym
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
