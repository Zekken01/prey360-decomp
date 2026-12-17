"""Find retail code that references a string (lis/addi pairs), and the function containing it.

Usage: python tools/xref.py <exact string or 0xADDRESS> [...]
"""
import os, sys, struct, bisect
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe
from match import ORIG
from fuzzy import retail_functions

img = pe.Image(ORIG)
text = img.section(".text")[0]
base = img.image_base + text.rva
raw = img.read(base, text.vsize)
funcs = retail_functions(img)
starts = [a for a, n in funcs]
d = img.data
for s in sys.argv[1:]:
    targets = []
    if s.startswith("0x"):
        targets.append(int(s, 16))
        i = -1
    else:
        i = d.find(s.encode() + b"\0")
    while i >= 0:
        if i == 0 or d[i - 1] == 0:
            targets.append(img.image_base + i)
        i = d.find(s.encode() + b"\0", i + 1)
    for t in targets:
        hi = (t + 0x8000) >> 16
        lo = t & 0xFFFF
        lis = {}
        for k in range(0, len(raw) - 3, 4):
            w, = struct.unpack_from(">I", raw, k)
            op = w >> 26
            if op == 15 and (w >> 16) & 31 == 0 and w & 0xFFFF == hi & 0xFFFF:
                lis[(w >> 21) & 31] = k
            elif op == 14 and (w & 0xFFFF) == lo and (w >> 16) & 31 in lis and k - lis[(w >> 16) & 31] < 0x200:
                va = base + k
                f = starts[bisect.bisect_right(starts, va) - 1]
                print('"%s" @%08x  ref %08x in function %08x' % (s, t, va, f))
