"""Show how retail leaves a function: every return with the instructions before it, and the jumps that share code.

A direct 'return 0' after a store is scheduled as li rN / li r3, 0 / stw; when the source jumps to a common return instead, r3 is still
free and is set after the store. That tells apart 'return false;' and 'goto' in long state machines (idSessionLocal::UpdateProfile).

Usage: python tools/exits.py <symbol text or retail va> [instructions before a return, default 5]
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe
from cmp import dis
from match import ORIG, ROOT


def main():
    want = sys.argv[1]; before = int(sys.argv[2]) if len(sys.argv) > 2 else 5
    I = pe.Image(ORIG); text = lambda b, a: ' '.join(dis(b, a)) if isinstance(dis(b, a), list) else dis(b, a)
    for l in open(os.path.join(ROOT, 'config', 'coverage_all.txt')):
        q = l.split(None, 3)
        if q[0] != want.lower() and (len(q) < 4 or want not in q[3]): continue
        a = int(q[0], 16); n = int(q[1]) // 4; print(q[0], q[3].strip() if len(q) > 3 else '')
        L = [text(I.read(a + 4 * i, 4), a + 4 * i).strip() for i in range(n)]
        for i, t in enumerate(L):
            p = t.split()
            if p[0] == 'blr' or (p[0] == 'b' and not a <= int(p[1], 16) < a + 4 * n):
                print('  %04x  %s' % (4 * i, ' ; '.join(L[max(0, i - before):i + 1])))
            elif p[0] == 'b': print('  %04x  -> %04x' % (4 * i, int(p[1], 16) - a))
        return


if __name__ == '__main__':
    main()
