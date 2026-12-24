"""List retail's calls of a function with the last instruction that sets each argument register before the call.

Compare with our source: when all of our callers pass the same constant, the linker drops the parameter or a test on it from
the function, which then differs from retail.

Usage: python tools/callargs.py <retail va> [registers, default r3,r4,r5,r6,r7,r8]
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, xref
from cmp import dis
from match import ORIG


def main():
    target = int(sys.argv[1], 16); regs = (sys.argv[2] if len(sys.argv) > 2 else 'r3,r4,r5,r6,r7,r8').split(',')
    I = pe.Image(ORIG); text = lambda d, a: ' '.join(dis(d, a)) if isinstance(dis(d, a), list) else dis(d, a)
    for a, n, name in xref.functions():
        try: d = I.read(a, n)
        except Exception: continue
        for i in range(0, len(d) - 3, 4):
            w = struct.unpack('>I', d[i:i + 4])[0]
            if w >> 26 != 18 or w & 2: continue
            o = w & 0x3fffffc; o -= 0x4000000 if o & 0x2000000 else 0
            if a + i + o != target: continue
            out = []
            for r in regs:
                for j in range(i - 4, max(i - 160, -1), -4):
                    t = text(d[j:j + 4], a + j).strip(); p = t.replace(',', ' ').split()
                    if len(p) > 1 and p[1] == r and not p[0].startswith(('st', 'cmp', 'mt')): out.append(t); break
                    if p[0] in ('bl', 'bctrl'): out.append(r + ' ?' if r != 'r3' else 'r3 = result'); break
            print('%08x %-44s %s' % (a + i, name[:44], ' | '.join(out)))


if __name__ == '__main__':
    main()
