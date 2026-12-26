"""Large constants (lis, lis + ori) that differ from retail, in every function of the reference link.

Usage: python tools/bigconst.py [link base, default build/snap/all_ref]

The comparisons skip a lis and what depends on it, because it usually is half of an address. A contents mask or a message number
is loaded the same way, so a wrong one does not show there. Addresses are left out here: both halves in 0x8200 to 0x8440, and addi
instead of ori. Found with it: the trace mask of DetermineAimAxis and a message of vxLive::ProcessNotifications.
"""
import sys
sys.path.insert(0, 'tools')
import pe, pv
from near2 import map_functions

if __name__ == '__main__':
    base = sys.argv[1] if len(sys.argv) > 1 else 'build/snap/all_ref'
    im = pe.Image(base + '.pe'); fs = {s: (a, n) for a, n, s in map_functions(open(base + '.map', encoding='latin1').read(), im)}
    words = lambda b: [int.from_bytes(b[i:i + 4], 'big') for i in range(0, len(b) - 3, 4)]
    address = lambda w: 0x8200 <= w & 0xffff < 0x8440
    count = found = 0
    for l in open('config/coverage_all.txt'):
        q = l.split(None, 3)
        if len(q) < 4 or q[3].strip() not in fs: continue
        name = q[3].strip(); a, n = fs[name]; va = int(q[0], 16); n = min(n, int(q[1])); count += 1
        A, B = words(im.read(a, n)), words(pv.R.read(va, n))
        if sum(x >> 26 == y >> 26 for x, y in zip(A, B)) < .95 * len(A): continue   # the instructions do not line up
        for i, (x, y) in enumerate(zip(A, B)):
            if x == y or (x ^ y) >> 16: continue   # only the number may differ
            if x >> 26 == 24 or x >> 26 == 15 and not (address(x) and address(y)):
                print('%08x %-5s ours %04x, retail %04x  %s' % (va + 4 * i, 'ori' if x >> 26 == 24 else 'lis', x & 0xffff, y & 0xffff, name)); found += 1
    print('%d functions, %d constants differ' % (count, found))
