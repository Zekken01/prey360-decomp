"""Shared helpers of pv.py, swapsig.py and variants.py: disassembly, and instructions with linker-dependent fields masked."""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, ppcmask
import cmp  # sets the path to capstone
import capstone
from findcode import map_functions
from match import ORIG

md = capstone.Cs(capstone.CS_ARCH_PPC, capstone.CS_MODE_32 | capstone.CS_MODE_BIG_ENDIAN)
R = pe.Image(ORIG)


def dis(w, a):
    l = list(md.disasm(w, a))
    return (l[0].mnemonic + ' ' + l[0].op_str) if l else '.long ' + w.hex()


def norm(image, a, n):
    c = image.read(a, n); m = ppcmask.mask_flow(c); out = []
    for i in range(0, n - 3, 4):
        w, = struct.unpack_from('>I', c, i); k = m[i:i + 4]
        if w >> 26 == 16: k = struct.pack('>I', w & 0xffff0003)
        out.append(k)
    return c, out
