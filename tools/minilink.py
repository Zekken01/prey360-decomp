"""Try a source change in seconds: LTCG-link a few objects instead of the whole image and compare functions.

Usage: python tools/minilink.py [-DNAME ...] <src.cpp,src.cpp,...> <obj sources,...|-> <symbol> <VA> [<symbol> <VA> ...]
  The first list is compiled again into build/mini (with the -D flags); the second names sources whose
  existing build/obj objects are linked in unchanged. Calls into files left out stay out of line, so a
  function can differ here for that reason alone: confirm with a full relink.
  -v prints the differing lines.
  -x exports the compared functions, so none of them is merged into its callers or loses an argument.
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pe, ppcmask, xdk, cc
from concurrent.futures import ThreadPoolExecutor
from findcode import map_functions
from cmp import dis, retail_len
from match import ROOT, ORIG, _link


def main():
    args = sys.argv[1:]
    defs = ["/" + a[1:] for a in args if a.startswith("-D")]
    verbose = "-v" in args
    export = "-x" in args
    args = [a for a in args if not a.startswith("-D") and a not in ("-v", "-x")]
    srcs, keep, pairs = args[0].split(","), args[1].split(",") if args[1] != "-" else [], args[2:]
    out = os.path.join(ROOT, "build", "mini")
    os.makedirs(out, exist_ok=True)

    def comp(s):
        obj = os.path.join(out, os.path.splitext(os.path.basename(s))[0] + ".obj")
        idl = ["/D__IDLIB__"] if os.sep + "idLib" + os.sep in os.path.abspath(s) else []
        rc, txt = xdk.run("cl", cc.FLAGS + os.environ.get("CCFLAGS", "").split() + idl + defs + cc.pch_flags(s, bool(idl), os.environ.get("CCFLAGS", "").split() + defs) + ["/Fo" + obj, os.path.abspath(s)], cwd=ROOT, timeout=300)
        if rc:
            raise SystemExit(txt)
        return obj
    with ThreadPoolExecutor(12) as pool:
        objs = list(pool.map(comp, srcs))
    objs += [cc.obj_path(s) for s in keep]
    rsp = os.path.join(out, "mini.rsp")
    open(rsp, "w").write("\n".join('"%s"' % o for o in objs))
    img, mp = _link("mini", out, rsp, ["/EXPORT:" + s for s in pairs[::2] if s.startswith("?")] if export else [])
    funcs = {f[2]: f for f in map_functions(mp, img)}
    orig = pe.Image(ORIG)
    for sym, va in zip(pairs[::2], pairs[1::2]):
        if sym not in funcs:
            print("missing  %s" % sym)
            continue
        rva = int(va, 16)
        ova, n, _ = funcs[sym]
        code = img.read(ova, n)
        while code.endswith(b"\0\0\0\0"):
            code = code[:-4]
        rcode = orig.read(rva, retail_len(orig, rva, len(code)))
        ma, mb = ppcmask.mask_words(code), ppcmask.mask_words(rcode)
        bad = [i for i in range(0, max(len(ma), len(mb)), 4) if ma[i:i + 4] != mb[i:i + 4]]
        print("%4d diffs  ours %5d retail %5d  %s" % (len(bad), len(code), len(rcode), sym))
        if verbose:
            a, b = dis(code, ova), dis(rcode, rva)
            for i in bad:
                k = i // 4
                print("  %04x ! %-38s %s" % (i, a[k][:38] if k < len(a) else "", b[k] if k < len(b) else ""))


if __name__ == "__main__":
    main()
