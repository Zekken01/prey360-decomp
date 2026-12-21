"""Find code that builds an address with lis + addi/load/store (hi/lo pairs).

For each retail function, tracks `lis rX, hi` and reports any later instruction in the same function
that adds or uses a 16-bit displacement on rX so that hi:lo falls inside [address, address + size).
Prints the function, the instruction address and the offset from the start of the range.

Usage: python tools/hiloref.py 0xADDRESS [size] [--names]
"""
import os, sys, struct, bisect
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe
from match import ROOT, ORIG
from fuzzy import retail_functions


def s16(v):
    return v - 0x10000 if v & 0x8000 else v


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    target = int(args[0], 16)
    size = int(args[1], 0) if len(args) > 1 else 4
    image = pe.Image(ORIG)
    funcs = sorted(retail_functions(image))
    names = {}
    mp = os.path.join(ROOT, "config", "match_all.txt")
    if os.path.exists(mp):
        for line in open(mp):
            f = line.split()
            if len(f) >= 4 and f[1] != "-":
                names[int(f[1], 16)] = f[3]
    seen = set()
    for start, length in funcs:
        hi = {}
        for va in range(start, start + length, 4):
            w = image.u32(va)
            op = w >> 26
            rd = (w >> 21) & 31
            ra = (w >> 16) & 31
            imm = w & 0xFFFF
            if op == 15 and ra == 0:			# lis rd, imm
                hi[rd] = (imm << 16) & 0xFFFFFFFF
                continue
            # addi, D-form loads/stores using ra as base
            if op in (14, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55) and ra in hi:
                addr = (hi[ra] + s16(imm)) & 0xFFFFFFFF
                if target <= addr < target + size:
                    key = (start, va)
                    if key not in seen:
                        seen.add(key)
                        print("%08x  %08x  +0x%x  %s" % (start, va, addr - target, names.get(start, "")))
            if op == 14 and rd in hi and rd != ra:
                hi.pop(rd, None)


if __name__ == "__main__":
    main()
