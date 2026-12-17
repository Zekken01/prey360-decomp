"""First real differences of many near misses at once (full link), to spot shared causes.

Usage: python tools/firstdiff.py <link name> [min diffs] [max diffs] [symbol filter]
Reads config/worklist_<name>.txt; prints, per function, the first two instructions that differ
after address masking (ours | retail).
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pe, ppcmask
from cmp import dis
from findcode import map_functions
from fuzzy import retail_functions
from match import ROOT, ORIG


def main():
    name = sys.argv[1]
    lo = int(sys.argv[2]) if len(sys.argv) > 2 else 1
    hi = int(sys.argv[3]) if len(sys.argv) > 3 else 4
    filt = sys.argv[4] if len(sys.argv) > 4 else ""
    link = os.path.join(ROOT, "build", "link")
    img = pe.Image(os.path.join(link, name + ".pe"))
    ours = {s: (va, n) for va, n, s in map_functions(open(os.path.join(link, name + ".map"),
                                                          encoding="latin1").read(), img)}
    orig = pe.Image(ORIG)
    rsize = dict(retail_functions(orig))
    for l in open(os.path.join(ROOT, "config", "worklist_%s.txt" % name)):
        d, n, rn, ra, sym = l.split(None, 4)
        sym = sym.strip()
        if not lo <= int(d) <= hi or filt not in sym or sym not in ours:
            continue
        va, n = ours[sym]
        ra = int(ra, 16)
        code = img.read(va, n)
        rcode = orig.read(ra, rsize.get(ra, n))
        ma, mb = ppcmask.mask_words(code), ppcmask.mask_words(rcode)
        a, b = dis(code, va), dis(rcode, ra)
        out = []
        for i in range(min(len(a), len(b))):
            if ma[4 * i:4 * i + 4] != mb[4 * i:4 * i + 4]:
                out.append("%04x %s | %s" % (4 * i, a[i], b[i]))
                if len(out) == 2:
                    break
        print("%-70s %s" % (sym[:70], " ; ".join(out)))


if __name__ == "__main__":
    main()
