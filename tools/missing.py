"""Where a function lacks named values: extra locals at every place of its source, as clones in one whole-program link.

Usage: python tools/missing.py <text in the symbol> [...]  [-k 1,2,3,4,6,8] [-p places at most]

For measuring only: such a local must never go into the source. A row that reaches 0+0 says how many values retail's source names
more than ours, from which place on; then look there for something that is computed and could have had a name.
"""
import sys
sys.path.insert(0, 'tools')
from clonetest import *
from flowmulti import opt
import collections

def places(f):
    """offsets behind the lines at which a statement can stand"""
    t = f.old; o = t.index('{') + 1; out = []; p = 0; depth = 0
    for l in t.split('\n'):
        a, p = p, p + len(l) + 1
        if a < o: continue
        s = l.split('//')[0].rstrip()
        if s.endswith((';', '{', '}')) and not s.lstrip().startswith(('#', 'case', 'default', 'for', 'else')) and t[p:].lstrip()[:4] != 'else' and t[p:].lstrip()[:1] != '#':
            out.append((p, l.strip()[:60]))
    return out

if __name__ == '__main__':
    K = [int(x) for x in opt('-k', '1,2,3,4,6,8').split(',')]; most = int(opt('-p', '14')); X = {}; W = {}
    a = [x for i, x in enumerate(sys.argv[1:]) if x[0] != '-' and sys.argv[i][:1] != '-' or i == 0]
    for part in a:
        f = fn(part); P = places(f); step = max(1, (len(P) + most - 1) // most); P = P[::step]; W[part] = P
        X[part] = [('%d %d' % (n, k), f.old[:p] + ''.join('	int zz%d = 1;\n' % z for z in range(k)) + f.old[p:]) for n, (p, _) in enumerate(P) for k in K]
    o = sys.stdout; sys.stdout = open(os.devnull, 'w')
    try: R = test(X)
    finally: sys.stdout = o
    for part in a:
        r = R.get(part, {}); print('==', part, '  extra locals:', ' '.join('%7d' % k for k in K))
        for n, (_, l) in enumerate(W[part]):
            print('   %-52s %s' % (l[:52], ' '.join('%7s' % (r.get('%d %d' % (n, k)) or '-').split('(')[0] for k in K)))
