"""Where our data stands at another distance than retail's: missing, extra, wrongly sized or misplaced globals.

Every function that is equal in both images forms the same addresses at the same instructions. That pairs our data
addresses with retail's, statics and members included. Sorted by address, the distance ours - retail must stay the same;
each change is an error in a declaration (size, order, a variable that retail does not have) or an alignment gap that
follows from an earlier one. Fix the first change of a region first: it moves everything behind it.

Usage: python tools/datashift.py [link base] [-r retail lo-hi] [-l (list every pair of the range in retail's order)] [-n least functions]
       python tools/datashift.py [link base] -places   (how much stands at the same offset in its section)
"""
import bisect, collections, os, re, struct, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path.insert(0, 'tools')
import pe
from findcode import map_functions


def uses(im, a, n):
    """{(instruction, is addi): address} formed with lis and a displacement"""
    w = struct.unpack('>%dI' % n, im.read(a, 4 * n)); hi = {}; r = {}; table = False
    for i, x in enumerate(w):
        table = (table or i > 0 and w[i - 1] == 0x4e800420) and a <= x < a + 4 * n       # a switch's addresses behind its bctr are no code
        if table: continue
        op, d, s, v = x >> 26, (x >> 21) & 31, (x >> 16) & 31, x & 0xffff
        v -= (v & 0x8000) * 2
        if op == 15 and s == 0: hi[d] = (v << 16) & 0xffffffff; continue
        if op == 14 and s in hi: t = hi[s] + v & 0xffffffff; r[i, 1] = t; hi[d] = t; continue
        if op == 24 and d in hi: t = hi[d] | (x & 0xffff); r[i, 1] = t; hi[s] = t; continue
        if 32 <= op <= 55 or op in (58, 62):
            if op in (58, 62): v &= ~3
            if s in hi: r[i, 0] = hi[s] + v & 0xffffffff
            if op in (32, 34, 40, 42, 58): hi.pop(d, None)
            continue
        if op == 18 and x & 1 or x == 0x4e800421: hi = {k: q for k, q in hi.items() if k > 12}
        elif op in (31, 19, 20, 21, 7, 8, 12, 13) and op != 19:
            if op == 31 and (x >> 1) & 0x3ff == 444 and d == (x >> 11) & 31 and d in hi: hi[s] = hi[d]       # mr
            elif op in (20, 21) or op == 31 and (x >> 1) & 0x3ff in (24, 26, 28, 444, 536, 824, 922, 954, 986): hi.pop(s, None)
            else: hi.pop(d, None)
    return r


def pairs(base):
    O, I = pe.Image('orig/default.pe'), pe.Image(base + '.pe'); text = open(base + '.map', encoding='latin1').read()
    F = {s: (a, n) for a, n, s in map_functions(text, I, libraries=True)}; bad = {l.split()[-1] for l in open('config/open.txt')}
    P = collections.defaultdict(lambda: collections.defaultdict(set))
    code = [(s.rva + I.image_base, s.rva + I.image_base + s.vsize) for s in I.section('.text')]
    rows = [l.split(None, 3) for l in open('config/coverage_all.txt')]
    for l in open('config/libmatch.txt'):       # the libraries' functions, by name
        q = l.split(None, 3); rows.append([q[0], q[1], 'OURS', q[3]])
    for q in rows:
        if len(q) < 4 or q[2] != 'OURS': continue
        s = q[3].strip()
        if s in bad or s not in F: continue
        n = min(F[s][1], int(q[1])) // 4
        a, b = uses(I, F[s][0], n), uses(O, int(q[0], 16), n)
        if a.keys() != b.keys(): continue
        for k in a:
            if not any(lo <= a[k] < hi for lo, hi in code): P[a[k]][b[k]].add(s)
    Y = sorted((int(m[2], 16), m[1], m[3].split()[-1]) for m in re.finditer(r'^ [0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(\S.*)$', text, re.M) if int(m[2], 16) >= 0x82000000)
    return P, Y


def places(P, base):
    """how many addresses have the same offset in their section as in retail, and the ranges that do not"""
    O, I = pe.Image('orig/default.pe'), pe.Image(base + '.pe')
    for name in ('.rdata', '.data'):
        o, i = O.section(name)[0], I.section(name)[0]; d = i.rva + I.image_base - o.rva - O.image_base; Q = []
        for x, m in P.items():
            y = max(m, key=lambda y: len(m[y])); b = y - o.rva - O.image_base
            if 0 <= b < o.vsize and len(m[y]) * 2 > sum(map(len, m.values())): Q.append((y, x - y == d))
        Q.sort(); print('%s: %d of %d addresses at the same offset' % (name, sum(k for y, k in Q), len(Q))); runs = []
        for y, k in Q:
            if not runs or runs[-1][2] != k and not (not k and False): runs.append([y, y, k, 0])
            runs[-1][1] = y; runs[-1][3] += 1
        for a, b, k, n in runs:
            if not k and n > 2: print('   off: %08x..%08x (%d)' % (a, b, n))


def main():
    a = sys.argv[1:]; opt = lambda k, d: a[a.index(k) + 1] if k in a else d
    base = a[0] if a and a[0][0] != '-' else 'build/snap/all_ref'
    P, Y = pairs(base); A = [y[0] for y in Y]
    if '-places' in a: return places(P, base)
    def near(x):
        i = bisect.bisect_right(A, x) - 1
        while i and Y[i - 1][0] == Y[i][0]: i -= 1
        return '%s+%x' % (Y[i][1][:46], x - Y[i][0]), Y[i][2]
    lo, hi = (int(x, 16) for x in opt('-r', '82000000-84000000').split('-')); least = int(opt('-n', '1'))
    Q = []
    for x, m in P.items():
        y = max(m, key=lambda y: len(m[y]))
        if lo <= y < hi and len(m[y]) >= least and len(m[y]) * 2 > sum(map(len, m.values())): Q.append((y, x, len(m[y]), min(m[y])))
    Q.sort(); last = None; k = 0
    for i, (y, x, n, f) in enumerate(Q):
        d = x - y
        if last is not None and d != last or '-l' in a:
            k += 1; nm, obj = near(x)
            print('%08x %08x %+7x  %-52s %-22s %3d %s' % (y, x, d - (last if last is not None else d), nm, obj[:22], n, f[:46]))
        last = d
    print('%d pairs, %d changes' % (len(Q), k))


if __name__ == '__main__':
    main()
