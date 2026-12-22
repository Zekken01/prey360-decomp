"""Diff one of our functions against retail with the instruction streams aligned, so an inserted or
missing instruction does not shift everything after it.

Usage: python tools/aligndiff.py <link name> <symbol> <retail VA> [-r]
Addresses are masked (ppcmask) and calls carry the callee's name where it is placed. Register
numbers are ignored unless -r is given. <link name> without _plain or _ref picks the closest link. The context line before each block is shown.
"""
import os, sys, re, difflib, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, ppcmask
from findcode import map_functions
from cmp import dis, retail_len
from match import ROOT, ORIG, best_link
from xprop import branch_target


def main():
    args = [a for a in sys.argv[1:] if a != "-r"]
    regs = "-r" in sys.argv
    name, sym, va = args[0], args[1], int(args[2], 16)
    if not name.endswith(("_plain", "_ref")):  # the closest of the links
        orig = pe.Image(ORIG)
        b = best_link(name, sym, va, retail_len(orig, va, 0) or 4)
        if b is None:
            raise SystemExit("no %s" % sym)
        name = b[0]
        print("(%s)" % name, end=" ")
    p = os.path.join(os.environ.get("LINKDIR") or os.path.join(ROOT, "build", "link"), name)
    img = pe.Image(p + ".pe")
    funcs = map_functions(open(p + ".map", encoding="latin1").read(), img)
    hit = [x for x in funcs if x[2] == sym]
    if not hit:
        raise SystemExit("no %s in %s" % (sym, name))
    f = hit[0]
    ours_at = {}
    for a, _, n in funcs:
        ours_at.setdefault(a, n)
    ret_at, placed = {}, {}
    base = name.replace("_plain", "").replace("_ref", "")
    for l in open(os.path.join(ROOT, "config", "coverage_%s.txt" % base)):
        w = l.split()
        if len(w) > 3 and w[3] != "-":
            ret_at[int(w[0], 16)] = w[3]
    for l in open(os.path.join(ROOT, "config", "match_%s.txt" % base)):
        w = l.split()
        if w[0] in ("EXACT", "MASKED"):
            placed[w[3]] = int(w[1], 16)
    known = {a for a, n in ret_at.items() if n.startswith("?") or n in placed} | set(placed.values())
    known -= {0x822E43C8, 0x822E2E30}  # operator delete and new, unresolved in our link
    code = img.read(f[0], f[1])
    while code.endswith(b"\0\0\0\0"):
        code = code[:-4]
    orig = pe.Image(ORIG)
    r = orig.read(va, retail_len(orig, va, len(code)))
    while r.endswith(b"\0\0\0\0"):
        r = r[:-4]

    def lines(c, at, names, ours):
        text, mask = dis(c, at), dis(ppcmask.mask_words(c), 0)
        out, keys = [], []
        for i, t in enumerate(text):
            w, = struct.unpack_from(">I", c, 4 * i)
            tgt = branch_target(w, at + 4 * i)
            m = mask[i]
            if tgt is not None and (w & 1 or not at <= tgt < at + len(c)):
                n = names.get(tgt, "%08x" % tgt)
                t = t.split()[0] + " " + n
                if ours and n in placed:
                    m = "call %08x" % placed[n]
                elif not ours:
                    m = "call %08x" % tgt if tgt in known else "call ext"
                elif tgt == img.image_base:  # unresolved in our link: the CRT, the XDK, assembly helpers
                    m = "call ext"
                else:
                    m = "call " + n
            elif w >> 26 in (16, 18):
                m = t.split()[0]
            if not regs:
                m = re.sub(r"\b([rf])\d+\b", r"\1", m)
                m = re.sub(r"\br\((?=)", "r(", m)
            out.append(t)
            keys.append(m)
        return out, keys
    a, ka = lines(code, f[0], ours_at, True)
    b, kb = lines(r, va, ret_at, False)
    print("%s ours %d retail %d" % (sym, len(code), len(r)))
    # an unplaced callee of ours and the retail address it is paired with count as the same call
    inv = {n: x for x, n in ret_at.items()}
    ka = ["call %08x" % inv[k[5:]] if k.startswith("call ") and k[5:] in inv else k for k in ka]
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, ka, kb, False).get_opcodes():
        if tag != "equal":
            print("%s @%04x   after: %s" % (tag, 4 * j1, b[j1 - 1] if j1 else ""))
            for x in a[i1:i2]:
                print("   ours   " + x[:110])
            for x in b[j1:j2]:
                print("   retail " + x[:110])


if __name__ == "__main__":
    main()
