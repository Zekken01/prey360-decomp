"""Find out how many named locals retail's source has, and where, from the order of commutative operands.

The code generator numbers the variables of a function and orders the operands of lwzx, stwx, add, fmuls ... by that number
modulo 32. So two identical inlined loops can have their operands in different order, and a variable more or less
(int count = list.Num(); instead of using the call twice) turns operands behind it around. This puts k unused, initialised
locals at every statement of a function and counts the operands that stand in the other order than in retail.

Usage: python tools/localshift.py <src.cpp> '<start of the function>' '<symbol>' [-k 1,2,3,...] [-j jobs] [-c a.cpp,b.cpp]
                                  [-r first-last]   (lines of the function) [-top n]
-c: companion sources of the small link, or re:<expression> for all sources that match; without them the function is
linked alone. It has to show the same swaps as the whole program (tools/swapsig.py). First line: the state without a change.
"""
import os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path[:0] = ['tools', 'build']
import pv, swapsig


def function(text, start):
    i = text.index(start); return i, text.index('\n}\n', i) + 3


def places(body):
    """[(offset, line number)]: where a declaration can stand"""
    out = []; o = 0
    for n, l in enumerate(body.split('\n')):
        o += len(l) + 1; s = re.sub(r'//.*', '', l).strip()
        if s.endswith((';', '{', '}', '*/')) and not s.startswith('#') and l[:1] in ('\t', ' ') or (n < 3 and s.endswith('{')):
            out.append((o, n))
    return out[:-1]


def main():
    a = sys.argv[1:]; opt = lambda f, d: a[a.index(f) + 1] if f in a else d
    path, start, sym = a[:3]; ks = [int(x) for x in opt('-k', '1').split(',')]
    va = next(l.split()[0] for l in open('config/coverage_all.txt') if l.split(None, 3)[-1].strip() == sym)
    text = open(path, encoding='latin1', newline='').read().replace('\r\n', '\n'); i, e = function(text, start); body = text[i:e]
    lo, hi = [int(x) for x in opt('-r', '0-99999').split('-')]
    V = [('base', [])]
    for o, n in places(body):
        if lo <= n <= hi:
            for k in ks:
                d = '\tint ' + ', '.join('shift%d_%d = 0' % (n, q) for q in range(k)) + ';\n'
                V.append(('line %d +%d' % (n, k), [(body, body[:o] + d + body[o:])]))
    pv.diff = swapsig.diff; pv.REF = False
    comp = opt('-c', '-')
    if comp.startswith('re:'):
        every = [x for l in ('idlib', 'game', 'engine') for x in open('config/files_%s.txt' % l).read().split()]
        comp = ','.join(x for x in every if x != path and re.search(comp[3:], x))
    R = pv.run(path, comp, [(sym, va)], V, jobs=int(opt('-j', '10')), export=True, show=1, quiet=True, full=True)
    print('base ', R[0][1], R[0][2]); L = body.split('\n'); ok = []
    for name, r, out in R[1:]:
        m = re.match(r'(\d+) of', r)
        if m: ok.append((int(m[1]), name, out))
    ok.sort(key=lambda x: x[0])
    for s, name, out in ok[:int(opt('-top', '25'))]:
        n = int(name.split()[1]); print('%3d  %-14s after %-60s %s' % (s, name, L[n].strip()[:60], out))
    print('%d trials, %d built' % (len(R) - 1, len(ok)))


if __name__ == '__main__':
    main()
