"""Disassemble retail code and show the strings it references.

Usage: python tools/rdis.py <VA> [count]       disassemble count instructions (default: to function end)
       python tools/rdis.py -s <VA> [...]        strings referenced by each function (one line each)
"""
import os, sys, struct
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.environ.get("PYLIB") or os.path.join(os.path.dirname(os.path.dirname(HERE)), "pylib"))
import capstone
import pe
from match import ORIG
from fuzzy import retail_functions

md = capstone.Cs(capstone.CS_ARCH_PPC, capstone.CS_MODE_32 | capstone.CS_MODE_BIG_ENDIAN)
_img = _funcs = None


def img():
    global _img
    if _img is None:
        _img = pe.Image(ORIG)
    return _img


def func_size(va):
    global _funcs
    if _funcs is None:
        _funcs = dict(retail_functions(img()))
    return _funcs.get(va)


def cstring(va, image=None):
    try:
        b = (image or img()).read(va, 120)
    except ValueError:
        return None
    end = b.find(b"\0")
    s = b[:end if end >= 0 else 120]
    if len(s) >= 2 and all(32 <= c < 127 or c in (9, 10) for c in s):
        return s.decode("latin1")
    return None


def string_refs(code, va, image=None, starts_only=False):
    """Strings addressed by lis rX,hi / addi rY,rX,lo pairs."""
    hi = {}
    out = []
    for i in range(0, len(code) - 3, 4):
        w, = struct.unpack_from(">I", code, i)
        op, rd, ra, imm = w >> 26, (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
        if op == 15 and ra == 0:
            hi[rd] = imm << 16
        elif op == 14 and ra in hi:
            a = (hi[ra] + (imm - 0x10000 if imm & 0x8000 else imm)) & 0xFFFFFFFF
            s = cstring(a, image)
            if s and starts_only:
                try:
                    if (image or img()).read(a - 1, 1) != b"\0":
                        s = None
                except ValueError:
                    s = None
            if s:
                out.append((va + i, s))
    return out


def main():
    a = sys.argv[1:]
    if a[0] == "-s":
        for x in a[1:]:
            va = int(x, 16)
            n = func_size(va) or 0x200
            refs = string_refs(img().read(va, n), va)
            print("%08x %5d  %s" % (va, n, " | ".join(s.replace("\n", "\\n")[:60] for _, s in refs[:6])))
        return
    va = int(a[0], 16)
    n = int(a[1]) * 4 if len(a) > 1 else (func_size(va) or 0x100)
    code = img().read(va, n)
    refs = dict(string_refs(code, va))
    for i in range(0, len(code), 4):
        ins = list(md.disasm(code[i:i + 4], va + i))
        t = "%s %s" % (ins[0].mnemonic, ins[0].op_str) if ins else ".long 0x" + code[i:i + 4].hex()
        s = refs.get(va + i)
        print("%08x  %-40s%s" % (va + i, t, ('  "%s"' % s.replace("\n", "\\n")[:70]) if s else ""))


if __name__ == "__main__":
    main()
