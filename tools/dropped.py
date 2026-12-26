"""Functions that stand in retail but that our retail-like link drops because nothing calls them.

Usage: python tools/dropped.py [link base] [-all]

The linker keeps an ordinary function if something calls it, even if every call is inlined. So each row is a call that retail's source has
and ours lacks: the code is written out by hand somewhere, or the call is missing.

Names in config/coverage_all.txt can be wrong where several functions have the same code. So a row whose name our link lacks only counts if
no function with the same code (addresses masked) stands between the same neighbours in our link; -all also prints those that have one.
A row can also be a piece of a function, or hold two small ones: both are tried.
Rows before the first function of ours after the library code (0x82166000 to 0x82410000) are Microsoft's and are left out.
"""
import bisect, collections, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe
from near2 import norm, R, map_functions
a = [x for x in sys.argv[1:] if x != '-all']; b = a[0] if a else 'build/snap/all_ref'
LIB = 0x82166000, 0x82410000


def key(im, va, n):
    x = list(norm(im, va, n)[1])
    while x and x[-1] == b'\0\0\0\0': x.pop()
    return tuple(x)


I = pe.Image(b + '.pe'); F = map_functions(open(b + '.map', encoding='latin1').read(), I)
at = {s: va for va, n, s in F}; K = collections.defaultdict(list)
for va, n, s in F: K[key(I, va, n)].append((va, s))
rows = [l.split(None, 3) for l in open('config/coverage_all.txt')]; rows = [(int(q[0], 16), int(q[1]), q[2], q[3].strip() if len(q) > 3 else '') for q in rows]
sure = lambda t: t and not re.search(r'\((a copy|same code)\)|__(catch|unwind)\$', t)
# neighbours: functions with one name, at the same distance from retail as the others around them
A = [(va, at[t.split()[0]]) for va, n, k, t in rows if k != 'LIB' and sure(t) and t.split()[0] in at and abs(at[t.split()[0]] - va) < 0x20000]; X = [x for x, _ in A]


def find(va, n, lo, hi):
    """functions of ours with the code of this stretch of retail, near this place"""
    return [(o, s) for o, s in K.get(key(R, va, n), []) if lo <= o <= hi]


n_ = t_ = 0
for j, (va, n, k, t) in enumerate(rows):
    if k == 'LIB' or LIB[0] <= va < LIB[1] or not t or re.search(r'__(catch|unwind)\$', t) or n < 12: continue
    s = [x for x in t.split() if x[0] in '?_']
    if not s or sure(t) and any(x.split(':')[-1] in at for x in s): continue
    i = bisect.bisect_left(X, va); near = [o for _, o in A[max(0, i - 6):i + 6]]; lo, hi = min(near) - 0x100, max(near) + 0x100
    h = find(va, n, lo, hi)
    for a in range(4):          # a piece of a function: together with the rows around it
        for z in range(4):
            if not h and a + z and 0 <= j - a and j + z < len(rows): h = find(rows[j - a][0], rows[j + z][0] + rows[j + z][1] - rows[j - a][0], lo, hi)
    for m in range(8, n, 8):    # two functions in one row
        if not h and find(va, m, lo, hi) and find(va + m, n - m, lo, hi): h = find(va, m, lo, hi)
    if h and '-all' in sys.argv: print('%08x %6d %s  is %08x %s' % (va, n, s[0][:70], h[0][0], h[0][1][:70]))
    if not h: n_ += 1; t_ += n; print('%08x %6d %s' % (va, n, t[:110]))
print(n_, 'functions,', t_, 'bytes')
