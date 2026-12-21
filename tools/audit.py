"""Check what the masked addresses of placed functions point at.

match.py counts a function as MASKED when only addresses differ, but masking also hides an offset into
a global object (lis + addi + lwz x(rN)), a different float constant, a different string or a call to
another function. This walks each placed function of ours and its retail counterpart together and
compares the targets:
  field   the same global at two different offsets: votes over all functions give each of our data
          symbols one retail address; a reference that puts it elsewhere, at an offset between two
          offsets that other functions agree on, is inconsistent
  const   a float or double constant with another value
  string  another string
  call    our callee is placed at one address and retail calls another

Usage: python tools/audit.py <link name> [-v]
Writes config/audit_<name>.txt: <kind,...> <retail VA> <size> <symbol> <detail>
"""
import os, sys, struct, bisect
from collections import defaultdict, Counter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, ppcmask
from findcode import map_functions
from match import ROOT, ORIG, link_names
from xprop import branch_target


def symbols(mp):
    out = {}
    for line in mp.splitlines():
        p = line.split()
        if len(p) >= 4 and ":" in p[0] and len(p[2]) == 8:
            try:
                out.setdefault(int(p[2], 16), p[1])
            except ValueError:
                pass
    return sorted(out.items())


def refs(code, va):
    """{word index: (opcode, address)} for D-form words whose base holds a known address."""
    val, out = {}, {}
    for i in range(len(code) // 4):
        w, = struct.unpack_from(">I", code, 4 * i)
        op, rd, ra, d = w >> 26, (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
        d = d - 0x10000 if d & 0x8000 else d
        if op == 18 and w & 1:
            out[i] = ("bl", branch_target(w, va + 4 * i))
            continue
        if op == 15:
            if ra == 0:
                val[rd] = (d << 16) & 0xFFFFFFFF
                out[i] = ("lis", 0)
            elif ra in val:
                val[rd] = (val[ra] + (d << 16)) & 0xFFFFFFFF
            else:
                val.pop(rd, None)
            continue
        if op in ppcmask.D_BASE and ra in val:
            t = (val[ra] + d) & 0xFFFFFFFF
            out[i] = (op, t)
            if op == 14:
                val[rd] = t
                continue
        if op in (14, 7, 8, 12, 13) or op in ppcmask.LOADS_GPR or op == 58:
            val.pop(rd, None)
        elif op in (24, 25, 26, 27, 28, 29, 20, 21, 23, 30):
            if op == 24 and rd in val:
                val[ra] = val[rd] | (w & 0xFFFF)
            else:
                val.pop(ra, None)
        elif op == 31:
            xo, rb = (w >> 1) & 0x3FF, (w >> 11) & 31
            if xo == 444 and rd == rb and rd in val:
                val[ra] = val[rd]
            elif xo in ppcmask.X31_NOWRITE:
                pass
            elif xo in ppcmask.X31_RA_DEST or xo in ppcmask.X31_UPDATE_RA:
                val.pop(ra, None)
            else:
                val.pop(rd, None)
        if w in (0x4E800020, 0x4E800420):
            val.clear()
    return out


def main():
    name, verbose = sys.argv[1], "-v" in sys.argv
    orig = pe.Image(ORIG)
    placed, order = {}, []
    for l in open(os.path.join(ROOT, "config", "match_%s.txt" % name)):
        p = l.split()
        if p[0] in ("EXACT", "MASKED"):
            placed[p[3]] = int(p[1], 16)
            order.append((p[3], int(p[1], 16), int(p[2])))
    links = []
    for ln in link_names(name):
        b = os.path.join(ROOT, "build", "link", ln)
        img = pe.Image(b + ".pe")
        mp = open(b + ".map", encoding="latin1").read()
        syms = symbols(mp)
        links.append((img, {n: (va, s) for va, s, n in map_functions(mp, img)}, syms, [a for a, _ in syms]))

    def readonly(img, a):
        for sec in img.sections:
            if 0 <= a - img.image_base - sec.rva < sec.vsize:
                return sec.name in (".rdata", ".text")
        return False

    WIDTH = {32: 4, 34: 1, 40: 2, 42: 2, 48: 4, 50: 8}  # lwz, lbz, lhz, lha, lfs, lfd

    def same_constant(img, op, x, y):
        """Read-only data on both sides with the same bytes (constants often have no symbol)."""
        if not (readonly(img, x) and readonly(orig, y)):
            return False
        if op in WIDTH:
            return img.read(x, WIDTH[op]) == orig.read(y, WIDTH[op])
        a, b = img.read(x, 64), orig.read(y, 64)
        return a[:8] == b[:8] or a.split(b"\0")[0] == b.split(b"\0")[0] != b""

    def cstr(img, a):
        try:
            return img.read(a, 200).split(b"\0")[0]
        except Exception:
            return None
    pairs, votes = [], defaultdict(Counter)
    for sym, rva, size in order:
        rc = orig.read(rva, size)
        best = None
        for k, (img, fn, syms, keys) in enumerate(links):
            if sym not in fn:
                continue
            c = img.read(fn[sym][0], size)
            if ppcmask.mask_words(c) == ppcmask.mask_words(rc) or ppcmask.equal_relaxed(c, rc):
                best = (k, fn[sym][0], c)
                break
        if not best:
            continue
        k, va, c = best
        img, fn, syms, keys = links[k]
        a, b = refs(c, va), refs(rc, rva)
        items = []
        for i, (op, x) in a.items():
            if i not in b or op == "lis":
                continue
            y = b[i][1]
            j = bisect.bisect_right(keys, x) - 1
            if j < 0:
                continue
            s, off = syms[j][1], x - keys[j]
            if op != "bl" and same_constant(img, op, x, y):
                continue
            items.append((i, op, k, x, y, s, off))
            if op != "bl" and not s.startswith(("??_C@", "__real@", "$SG")) and off < 0x100000:
                votes[s][(y - off) & 0xFFFFFFFF] += 1
        pairs.append((sym, rva, size, items))
    # Extent of each global as far as other functions vouch for it. An unnamed static that follows a named
    # one is charged to the named one with a large offset; outside the span nothing can be said.
    span, agree = {}, defaultdict(set)
    for sym, rva, size, items in pairs:
        for i, op, k, x, y, s, off in items:
            if s in votes and (y - off) & 0xFFFFFFFF == votes[s].most_common(1)[0][0]:
                agree[s].add(off)
    for s in votes:
        v = agree[s]
        span[s] = (min(v), max(v)) if len(v) >= 3 else (1, 0)
    out, kinds, nbytes = [], Counter(), 0
    result = {}  # several of our functions can share a masked body: a retail address is fine if any fits
    for sym, rva, size, items in pairs:
        bad = []
        for i, op, k, x, y, s, off in items:
            img = links[k][0]
            if op == "bl":
                if off == 0 and s in placed and placed[s] != y:
                    bad.append(("call", "+%x %s placed %08x, retail calls %08x" % (4 * i, s, placed[s], y)))
            elif op in (48, 50) and s.startswith("__real@"):
                n = 4 if op == 48 else 8
                if img.read(x, n) != orig.read(y, n):
                    bad.append(("const", "+%x %s retail %s" % (4 * i, s, orig.read(y, n).hex())))
            elif s.startswith("??_C@"):
                if op == 14 and off == 0 and cstr(img, x) != cstr(orig, y):
                    bad.append(("string", "+%x %r retail %r" % (4 * i, cstr(img, x), cstr(orig, y))))
            elif s in votes:
                (b0, n0), = votes[s].most_common(1)
                here = (y - off) & 0xFFFFFFFF
                lo, hi = span[s]
                if here != b0 and n0 > votes[s][here] and lo <= off <= hi:
                    bad.append(("field", "+%x %s+0x%x: retail %+d" % (4 * i, s, off, here - b0)))
        if rva not in result or len(bad) < len(result[rva][2]):
            result[rva] = (sym, size, bad)
    for rva, (sym, size, bad) in sorted(result.items()):
        if bad:
            ks = sorted({b[0] for b in bad})
            for q in ks:
                kinds[q] += 1
            nbytes += size
            out.append((",".join(ks), rva, size, sym, bad))
    with open(os.path.join(ROOT, "config", "audit_%s.txt" % name), "w", newline="\n") as f:
        for ks, rva, size, sym, bad in out:
            f.write("%-18s %08x %6d %s  %s\n" % (ks, rva, size, sym, bad[0][1]))
            if verbose:
                print(ks, "%08x" % rva, sym)
                for b in bad[:6]:
                    print("    ", b[0], b[1])
    print("checked %d placed retail functions; %d (%d bytes) point at something else: %s" % (
        len(result), len(out), nbytes, ", ".join("%s %d" % kv for kv in kinds.most_common())))


if __name__ == "__main__":
    main()
