"""Compare where our link and retail place the zero and initialised data of every source file.

tools/dataorder.py looks inside one file; this lists all known globals in our order and marks the places where retail's
address runs backwards or jumps, which shows globals that belong to another file or another data region (a missing or extra
`= 0`, static, or a definition in the wrong file).

Usage: python tools/dataregion.py [link base] [-a]   (-a lists everything)
"""
import bisect, collections, os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path.insert(0, 'tools')
import pe
from dataorder import uses
from findcode import map_functions


def table(base):
    """[(our address, retail address, votes, symbol, object)] of every global named in our map"""
    I, R = pe.Image(base + '.pe'), pe.Image('orig/default.pe'); T = open(base + '.map', encoding='latin1').read()
    F = {s: (a, n) for a, n, s in map_functions(T, I)}; S = []
    code = [(I.image_base + s.rva, I.image_base + s.rva + s.vsize) for s in I.sections if s.name == '.text']
    for m in re.finditer(r'^\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(.*)$', T, re.M):
        v = int(m[2], 16)
        if not any(a <= v < b for a, b in code): S.append((v, m[1], m[3].split()[-1]))
    S.sort(); A = [a for a, _, _ in S]; C = collections.defaultdict(collections.Counter)
    for l in open('config/coverage_all.txt'):
        p = l.split(None, 3)
        if len(p) < 4 or p[2] != 'OURS' or p[3].strip() not in F: continue
        va, sz = int(p[0], 16), int(p[1]); a, n = F[p[3].strip()]
        if n != sz: continue
        u, v = uses(I, a, n // 4), uses(R, va, n // 4)
        if [i for i, _ in u] != [i for i, _ in v]: continue
        for (_, x), (_, y) in zip(u, v): C[x][y] += 1
    out = []
    for x in sorted(C):
        (y, c), t = C[x].most_common(1)[0], sum(C[x].values()); q = S[bisect.bisect(A, x) - 1]
        if c * 2 <= t or (x - y) % 0x10000 == 0: continue        # the pairing guessed a shared low half
        if q[0] == x: out.append((x, y, c, q[1], q[2]))
    return out


def main():
    a = sys.argv[1:]; every = '-a' in a; a = [x for x in a if x != '-a']
    t = [r for r in table(a[0] if a else 'build/snap/all_ref') if not r[3].startswith(('??_C@', '__real@', '??_7', '??_R'))]
    # longest run of entries whose retail addresses rise: the rest is out of place
    import itertools
    tails, idx, prev = [], [], [-1] * len(t)
    for i, r in enumerate(t):
        k = bisect.bisect_left(tails, r[1])
        if k == len(tails): tails.append(r[1]); idx.append(i)
        else: tails[k] = r[1]; idx[k] = i
        prev[i] = idx[k - 1] if k else -1
    keep = set(); i = idx[-1]
    while i >= 0: keep.add(i); i = prev[i]
    for i, r in enumerate(t):
        if every or i not in keep: print('%s %08x %08x %4d %s  %s' % (' ' if i in keep else '*', r[0], r[1], r[2], r[3][:70], r[4]))
    print('%d globals, %d out of place' % (len(t), len(t) - len(keep)))


if __name__ == '__main__':
    main()
