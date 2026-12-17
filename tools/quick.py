"""Fast check of one function: compile its source file without /GL and compare the object code with
a retail address.

Without /GL the compiler generates code per file, so calls into other files and some inlining can
differ from the LTCG link; the function's own shape (stack frame, field offsets, instruction order)
is usually the same. Relocated fields are ignored.

Usage: python tools/quick.py <source.cpp> <symbol substring> <retail VA> [extra cl flags...]
       python tools/quick.py - <exact symbol> <retail VA>   (finds the source from build/link/all.map)
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, xdk, cc, ppcmask
from libmatch import coff_functions
from match import ORIG
from fuzzy import retail_functions
from cmp import dis


def find_source(sym):
    """The source file of sym, from the object named for it in build/link/all.map."""
    mp = os.path.join(xdk.ROOT, "build", "link", "all.map")
    obj = None
    for line in open(mp, encoding="latin1"):
        p = line.split()
        if len(p) >= 5 and p[1] == sym:
            obj = p[-1].split(":")[-1]
            break
    if not obj or not obj.endswith(".obj"):
        raise SystemExit("%s is not in all.map" % sym)
    base = obj[:-4]
    for d, _, files in os.walk(os.path.join(xdk.ROOT, "src")):
        for ext in (".cpp", ".c"):
            if base + ext in files:
                return os.path.join(d, base + ext)
    raise SystemExit("no source for " + obj)


def main():
    src, sub, rva = sys.argv[1], sys.argv[2], int(sys.argv[3], 16)
    if src == "-":
        src = find_source(sub)
    extra = sys.argv[4:]
    obj = os.path.join(xdk.ROOT, "build", "quick.obj")
    flags = [f for f in cc.FLAGS if f != "/GL"]
    defs = ["/D__IDLIB__"] if os.sep + "idLib" + os.sep in os.path.abspath(src) else []
    rc, out = xdk.run("cl", flags + defs + extra + ["/Fo" + obj, os.path.abspath(src)], cwd=xdk.ROOT, timeout=600)
    if rc:
        print(out)
        raise SystemExit(1)
    funcs = [f for f in coff_functions(open(obj, "rb").read()) if sub in f[0]]
    exact = [f for f in funcs if f[0] == sub]
    funcs = exact or funcs
    if len(funcs) != 1:
        print("\n".join(f[0] for f in funcs[:40]) or "no such symbol")
        return
    sym, code, masks = funcs[0]
    while code.endswith(b"\0\0\0\0") and len(masks) and not masks[-1]:
        code, masks = code[:-4], masks[:-1]
    img = pe.Image(ORIG)
    rn = dict(retail_functions(img)).get(rva, len(code))
    rcode = img.read(rva, rn)
    a, b = dis(code, 0), dis(rcode, rva)
    ma, mb = ppcmask.mask_words(code), ppcmask.mask_words(rcode)
    bad = 0
    print("%s  ours %d bytes, retail %08x %d bytes" % (sym, len(code), rva, len(rcode)))
    for i in range(max(len(a), len(b))):
        x = a[i] if i < len(a) else ""
        y = b[i] if i < len(b) else ""
        same = code[4 * i:4 * i + 4] == rcode[4 * i:4 * i + 4]
        rel = i < len(masks) and masks[i]
        mok = ma[4 * i:4 * i + 4] == mb[4 * i:4 * i + 4] and i < len(a) and i < len(b)
        flag = " " if same else ("~" if (rel or mok) else "!")
        bad += flag == "!"
        print("%04x %s %-38s %s" % (4 * i, flag, x[:38], y))
    print("%d differing instructions" % bad)


if __name__ == "__main__":
    main()
