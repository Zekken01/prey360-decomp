"""Side-by-side disassembly of one of our functions and a retail address.

Usage: python tools/cmp.py <link name> <symbol substring> [retail VA]
  Without a VA, uses the address config/match_<name>.txt recorded.
Lines that differ after address masking are marked '!'; masked-only differences '~'.
Needs capstone (pip install --target "<F:>/pylib" capstone; $PYLIB or ../pylib).
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.environ.get("PYLIB") or os.path.join(os.path.dirname(os.path.dirname(HERE)), "pylib"))
import capstone
import pe, ppcmask
from findcode import map_functions
from match import ROOT, ORIG

md = capstone.Cs(capstone.CS_ARCH_PPC, capstone.CS_MODE_32 | capstone.CS_MODE_BIG_ENDIAN)


def dis(code, va):
    out = []
    for i in range(0, len(code), 4):
        w = code[i:i + 4]
        ins = list(md.disasm(w, va + i))
        out.append("%s %s" % (ins[0].mnemonic, ins[0].op_str) if ins else ".long 0x%s" % w.hex())
    return out


def retail_len(img, va, default):
    for a, n in img.functions():
        if a == va:
            return n
    return default


def main():
    name, sub = sys.argv[1], sys.argv[2]
    link = os.environ.get("LINKDIR") or os.path.join(ROOT, "build", "link")
    img = pe.Image(os.path.join(link, name + ".pe"))
    mp = open(os.path.join(link, name + ".map"), encoding="latin1").read()
    cands = [f for f in map_functions(mp, img) if sub in f[2]]
    exact = [f for f in cands if f[2] == sub]
    if exact:
        cands = exact
    if len(cands) != 1:
        print("\n".join(c[2] for c in cands[:40]) or "no such symbol")
        return
    va, n, sym = cands[0]
    code = img.read(va, n)
    while code.endswith(b"\0\0\0\0"):
        code = code[:-4]
    if len(sys.argv) > 3:
        rva = int(sys.argv[3], 16)
    else:
        rva = None
        for line in open(os.path.join(ROOT, "config", "match_%s.txt" % name)):
            p = line.split()
            if p[3] == sym and p[1] != "-":
                rva = int(p[1], 16)
        if rva is None:
            raise SystemExit("no retail address for %s; give one" % sym)
    orig = pe.Image(ORIG)
    rn = retail_len(orig, rva, len(code))
    rcode = orig.read(rva, rn)
    a, b = dis(code, va), dis(rcode, rva)
    ma, mb = ppcmask.mask_words(code), ppcmask.mask_words(rcode)
    print("%s  ours %d bytes, retail %08x %d bytes" % (sym, len(code), rva, len(rcode)))
    bad = 0
    for i in range(max(len(a), len(b))):
        x = a[i] if i < len(a) else ""
        y = b[i] if i < len(b) else ""
        raw_eq = code[4 * i:4 * i + 4] == rcode[4 * i:4 * i + 4]
        m_eq = ma[4 * i:4 * i + 4] == mb[4 * i:4 * i + 4] and i < len(a) and i < len(b)
        flag = " " if raw_eq else ("~" if m_eq else "!")
        bad += flag == "!"
        print("%04x %s %-38s %s" % (4 * i, flag, x[:38], y))
    print("%d differing instructions" % bad)


if __name__ == "__main__":
    main()
