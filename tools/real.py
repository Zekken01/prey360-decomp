"""Which functions of the single link really differ from retail, and which are only listed with a wrong start or size.

The function list of retail comes from the exception directory and, for leaf functions, from guesses: some
rows start in the middle of a function, end too early, or take in the exception words of the next function.
Every row is compared over the whole length of our function, first at its own address and then at the starts
around it from which our function would still reach the row.

Values that depend on where things are linked are masked: the operands of lis, what is added to a register
loaded by lis, calls and jump tables (by offset). Floating point constants are compared by value. Strings and global offsets are therefore NOT checked
here (tools/audit.py does that), and a row that calls a function of another name is reported as such.

Usage: python tools/real.py [rem.txt] [link base] [--fix]
rem.txt: lines "<structural> <registers>r <va> <size> <ours>/<retail> <object> <symbol>" (default build/rem.txt)
link base: .pe and .map of the link (default build/snap/all_ref)
Writes build/equal_rows.txt and build/real.txt; with --fix also config/func_fix.txt: "<va> <size> <symbol>",
the true start and size of the rows that are equal but split by the list: they start elsewhere or are longer.
Rows with the right start that only take in padding or exception words at the end are not in that file.
"""
import difflib, os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe
from cmp import dis
from findcode import map_functions
from match import ROOT, ORIG

REACH = 400     # how far before a row its function may start, in instructions


def handler(mapfile, img):
    """Address of __CxxFrameHandler in this link; the image base when the link leaves the libraries out."""
    m = re.search(r"\s__CxxFrameHandler\s+([0-9a-f]{8})\s", open(mapfile, encoding="latin1").read())
    return int(m[1], 16) if m and int(m[1], 16) else img.image_base


def trim(w, unresolved):
    """Our function without what the map counts in: padding and the exception words of the next function."""
    w = list(w)
    while w:
        if w[-1] == 0:
            w.pop()
        elif len(w) > 2 and w[-2] == unresolved:    # __CxxFrameHandler, then its table
            del w[-2:]
        else:
            break
    return w


def constant(img, va, n):
    """The bytes at an address of the read-only data, else nothing."""
    for s in img.sections:
        if s.name == ".rdata" and s.rva <= va - img.image_base <= s.rva + min(s.vsize, s.rsize) - n:
            return img.read(va, n)
    return b""


def text(img, a, n, names):
    """Instructions as text: branches inside by offset, calls by name, jump tables by offset, addresses masked,
    floats that are loaded from a known address by value (retail and our link lay the constants out differently)."""
    raw = img.read(a, 4 * n)
    words = struct.unpack(">%dI" % (len(raw) // 4), raw)
    out, calls = [], []
    hi, at = {}, {}     # hi: the address in a register, as far as lis and addi give it; at: the same at branch targets
    for i, x in enumerate(dis(raw, a)):
        x = x.split("#")[0].strip()
        if i and re.match(r"(b|blr|bctr)( |$)", last):
            hi = {}
        last = x
        for r, v in at.get(i, {}).items():
            hi.setdefault(r, v)
        if a <= words[i] < a + 4 * n and words[i] % 4 == 0:
            out.append("table +%d" % ((words[i] - a) // 4))
            continue
        p = re.split(r"[ ,()]+", x)
        m = re.search(r"0x(8[0-9a-f]{7})$", x)
        if m and x[0] == "b":
            t = int(m[1], 16)
            if a <= t < a + 4 * n:
                for r, v in hi.items():
                    at.setdefault((t - a) // 4, {}).setdefault(r, v)
                out.append(x.replace(m[0], "+%d" % ((t - a) // 4)))
            else:
                out.append(x.replace(m[0], "@"))
                calls.append((i, names.get(t, "?")))
            if p[0] == "bl":
                hi = {r: v for r, v in hi.items() if int(r[1:]) > 13}
            continue
        if p[0] == "bctrl":
            hi = {r: v for r, v in hi.items() if int(r[1:]) > 13}
        if p[0] == "lis":
            hi[p[1]] = (int(p[2], 0) << 16) & 0xFFFFFFFF
            out.append("lis %s, A" % p[1])
            continue
        new = None
        m = re.match(r"(\w+) (\w+), (\S+)\((r\d+)\)$", x)
        if m and hi.get(m[4]):
            v = (hi[m[4]] + int(m[3], 0)) & 0xFFFFFFFF
            f = constant(img, v, 4 if m[1] == "lfs" else 8) if m[1] in ("lfs", "lfd") else b""
            if len(f) >= 4:
                x = "%s %s, =%s" % (m[1], m[2], f.hex())
            else:
                x = "%s %s, A(%s)" % (m[1], m[2], m[4])
        elif p[0] in ("addi", "ori") and hi.get(p[2]):
            new = hi[p[2]] + int(p[3], 0) & 0xFFFFFFFF
            x = "%s %s, %s, A" % (p[0], p[1], p[2])
        elif p[0] == "mr" and hi.get(p[2]):
            new = hi[p[2]]
        if len(p) > 1 and p[0][:2] != "st" and p[0][:3] != "cmp":
            hi.pop(p[1], None)
            if new:
                hi[p[1]] = new
        out.append(x)
    return out, calls


def main():
    arg = [a for a in sys.argv[1:] if a[0] != "-"]
    rem = arg[0] if arg else os.path.join(ROOT, "build", "rem.txt")
    base = arg[1] if len(arg) > 1 else os.path.join(ROOT, "build", "snap", "all_ref")
    orig, img = pe.Image(ORIG), pe.Image(base + ".pe")
    fs = map_functions(open(base + ".map", encoding="latin1").read(), img, libraries=True)
    ours, onames = {s: (a, n) for a, n, s in fs}, {a: s for a, n, s in fs}
    frame = handler(base + ".map", img)
    cov = {}
    for l in open(os.path.join(ROOT, "config", "coverage_all.txt")):
        q = l.split(None, 3)
        cov[int(q[0], 16)] = (int(q[1]), q[2], q[3].strip())
    rnames = {a: c[2] for a, c in cov.items() if c[2] != "-"}
    # other names for the same address, and other addresses for the same name: a row can carry the wrong one of two twins
    alt, homes = {}, {}
    for a, c in cov.items():
        if c[1] == "OURS":
            homes.setdefault(c[2], set()).add(a)
    for f, k in (("pairs.txt", 0), ("match_all.txt", 1)):
        for l in open(os.path.join(ROOT, "config", f)):
            q = l.split()
            if len(q) > k + 1 and re.match(r"[0-9a-f]{8}$", q[k]) and q[-1][0] in "?_":
                alt.setdefault(int(q[k], 16), set()).add(q[-1])
                homes.setdefault(q[-1], set()).add(int(q[k], 16))

    def same(sym, at):
        """our function sym is equal to retail at this address; its length in instructions, or 0"""
        if sym not in ours:
            return 0
        a, n = ours[sym]
        w = trim(struct.unpack(">%dI" % (n // 4), img.read(a, n // 4 * 4)), frame)
        return len(w) if text(img, a, len(w), onames)[0] == text(orig, at, len(w), rnames)[0] else 0

    equal, real, fix, gone = [], [], [], 0
    for l in open(rem):
        q = l.split()
        if len(q) < 7:
            continue
        row, size, sym = int(q[2], 16), int(q[3]), q[-1]
        if sym not in ours:
            gone += 1
            continue
        a, n = ours[sym]
        w = trim(struct.unpack(">%dI" % (n // 4), img.read(a, n // 4 * 4)), frame)
        n = len(w)
        ops = [x >> 26 for x in w if not a <= x < a + 4 * n]
        X, cx = text(img, a, n, onames)
        found = None
        for k in range(0, REACH):
            if k and k > n + 1:
                break
            r = orig.read(row - 4 * k, 4 * n)
            if len(r) < 4 * n:
                continue
            v = struct.unpack(">%dI" % n, r)
            if [y >> 26 for x, y in zip(w, v) if not a <= x < a + 4 * n] != ops:
                continue
            Y, cy = text(orig, row - 4 * k, n, rnames)
            if X == Y:
                found = row - 4 * k, cy
                break
        if not found and struct.unpack(">I", orig.read(row, 4))[0] == 0:    # the row starts on padding
            Y, cy = text(orig, row + 4, n, rnames)
            if X == Y:
                found = row + 4, cy
        if found and found[0] != row and cov.get(found[0], (0, "", sym))[1:] not in (("OURS", sym), ("UNKNOWN", "-"), ("PAIRED", sym), ("", sym)):
            found = None    # a function of the same shape in front of it, which is placed already
        if not found:
            other = [t for t in alt.get(row, ()) if t != sym and same(t, row)]
            if other:
                equal.append("%08x %s  is %s" % (row, sym, other[0]))
                continue
            if any(h < row < h + 4 * same(sym, h) + 8 for h in homes.get(sym, ()) if h < row):
                equal.append("%08x %s  is its end" % (row, sym))
                continue
        if found:
            start, cy = found
            odd = ["calls %s, retail %s" % (x[1], y[1]) for x, y in zip(cx, cy)
                   if x[1] != y[1] and "?" not in (x[1], y[1]) and "(a copy)" not in y[1]]
            wrong = (start, 4 * n) != (row, size)
            equal.append("%08x %s%s%s" % (row, sym, "  start %08x size %d" % (start, 4 * n) if wrong else "",
                                          "  " + "; ".join(odd) if odd else ""))
            if (start != row or 4 * n > size) and not odd:
                fix.append((start, 4 * n, sym))
        else:
            Y, _ = text(orig, row, size // 4, rnames)
            f = lambda L: [re.sub(r"\b[rf]\d+\b", "r", x) for x in L]
            d = sum(max(j - i, t - p) for o, i, j, p, t in difflib.SequenceMatcher(None, f(X), f(Y), False).get_opcodes()
                    if o != "equal")
            real.append((d, sum(x != y for x, y in zip(X, Y)) if len(X) == len(Y) else -1, "%08x" % row, len(X), len(Y), q[5], sym))
    open(os.path.join(ROOT, "build", "equal_rows.txt"), "w").write("\n".join(equal) + "\n")
    real.sort()
    open(os.path.join(ROOT, "build", "real.txt"), "w").write("".join("%4d %4d %s %5d/%-5d %-28s %s\n" % r for r in real))
    print("%d equal (%d of them listed with a wrong start or size), %d different, %d not in the link"
          % (len(equal), len([e for e in equal if " start " in e]), len(real), gone))
    if "--fix" in sys.argv:
        with open(os.path.join(ROOT, "config", "func_fix.txt"), "w", newline="\n") as o:
            for a, n, s in sorted(set(fix)):
                o.write("%08x %d %s\n" % (a, n, s))


if __name__ == "__main__":
    main()
