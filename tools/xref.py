"""Find retail code that addresses a data range through lis/addi (or lis/load/store) pairs.

Usage: python tools/xref.py <start VA> [end VA]
Prints the instruction address, the function it falls in (from config/coverage_all.txt) and the
address it forms.
"""
import os, sys, struct, bisect
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe
from match import ROOT, ORIG


def functions():
    out = []
    path = os.path.join(ROOT, "config", "coverage_all.txt")
    for line in open(path):
        f = line.split()
        if len(f) >= 4:
            out.append((int(f[0], 16), int(f[1]), f[3] if f[3] != "-" else f[2]))
    out.sort()
    return out


def main():
    lo = int(sys.argv[1], 16)
    hi = int(sys.argv[2], 16) if len(sys.argv) > 2 else lo + 4
    img = pe.Image(ORIG)
    funcs = functions()
    starts = [f[0] for f in funcs]
    base = img.image_base if hasattr(img, "image_base") else 0x82000000
    for s in img.sections:
        if not s.name.startswith(".text"):
            continue
        va0 = base + s.rva
        code = img.read(va0, s.vsize - s.vsize % 4)
        his = {}
        for i in range(0, len(code), 4):
            w, = struct.unpack_from(">I", code, i)
            op, rd, ra, imm = w >> 26, (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
            simm = imm - 0x10000 if imm & 0x8000 else imm
            if op == 15 and ra == 0:
                his[rd] = (imm << 16) & 0xFFFFFFFF
                continue
            # addi, lwz, lbz, lhz, stw, stb, sth, lfs, stfs, lfd, stfd
            if op in (14, 32, 34, 40, 36, 38, 44, 48, 52, 50, 54) and ra in his:
                a = (his[ra] + simm) & 0xFFFFFFFF
                if lo <= a < hi:
                    va = va0 + i
                    k = bisect.bisect_right(starts, va) - 1
                    name = funcs[k][2] if k >= 0 and va < funcs[k][0] + funcs[k][1] else "?"
                    print("%08x %08x %s" % (va, a, name[:100]))
            if op == 14 and rd != ra:
                his.pop(rd, None)


if __name__ == "__main__":
    main()
