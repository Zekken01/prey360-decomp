"""Compare the order of each source file's globals in our link with retail.

Every function that is equal in both images uses the same globals at the same places, so it tells the retail address of
each of our globals. The addresses follow the order of declaration, and they decide which globals share a base register.
A file whose globals stand in another order than in retail needs its declarations moved.

Usage: python tools/dataorder.py [link base] [-f <object name>]   (-f prints the whole list of one file)
"""
import bisect, collections, os, struct, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path.insert(0, 'tools'); sys.path.insert(0, 'build')
import pe
from findcode import map_functions


def uses(im, a, n):
    """(instruction index, address) of the globals a function forms with lis and a second instruction"""
    w = struct.unpack('>%dI' % n, im.read(a, 4 * n)); hi = {}; r = []
    for i, x in enumerate(w):
        op, d, s, v = x >> 26, (x >> 21) & 31, (x >> 16) & 31, x & 0xffff
        v -= (v & 0x8000) * 2
        if op == 15 and s == 0:
            hi[d] = (v << 16) & 0xffffffff
        elif op == 14 and s in hi:
            r.append((i, (hi[s] + v) & 0xffffffff)); hi.pop(d, None)
        elif 32 <= op <= 55 and s in hi:
            r.append((i, (hi[s] + v) & 0xffffffff))
            if op in (32, 34, 40, 42): hi.pop(d, None)
        elif op == 18 and x & 1:
            hi = {k: q for k, q in hi.items() if k > 12}
    return r


def main():
    a = sys.argv[1:]; one = None
    if '-f' in a: k = a.index('-f'); one = a[k + 1]; del a[k:k + 2]
    base = a[0] if a else 'build/snap/all_ref'
    ours = pe.Image(base + '.pe'); retail = pe.Image('orig/default.pe'); text = open(base + '.map', encoding='latin1').read()
    F = {s: (v, n) for v, n, s in map_functions(text, ours)}
    data = {}
    code = [(ours.image_base + s.rva, ours.image_base + s.rva + s.vsize) for s in ours.sections if s.name == '.text']
    for l in text.split('\n'):
        p = l.split()
        if len(p) >= 4 and len(p[0]) == 13 and p[0][4] == ':' and len(p[2]) == 8 and p[-1].endswith('.obj'):
            try: v = int(p[2], 16)
            except ValueError: continue
            if not any(x <= v < y for x, y in code) and not p[1].startswith(('??_C@', '__real@', '??_7', '??_R')): data.setdefault(v, (p[1], p[-1]))
    keys = sorted(data); open_ = {l.split()[-1] for l in open('config/open.txt')}
    where = {}
    for l in open('config/coverage_all.txt'):
        q = l.split(None, 3)
        if len(q) > 3 and q[2] == 'OURS' and '(a copy)' not in q[3]: where.setdefault(q[3].strip(), int(q[0], 16))
    vote = collections.defaultdict(collections.Counter)
    for s, (v, n) in F.items():
        if s in where and s not in open_:
            x = uses(ours, v, n // 4); y = uses(retail, where[s], n // 4)
            if [i for i, _ in x] != [i for i, _ in y]: continue
            for (_, g), (_, h) in zip(x, y):
                k = bisect.bisect(keys, g) - 1
                if k >= 0 and g - keys[k] < 0x40000: vote[keys[k]][h - (g - keys[k])] += 1
    files = collections.defaultdict(list)
    for v, c in vote.items():
        (h, m), t = c.most_common(1)[0], sum(c.values())
        if m * 2 > t: files[data[v][1]].append((v, h, data[v][0], m))
    out = []
    for f, L in files.items():
        L.sort(); bad = 0
        for sec in ours.sections:
            lo, hi = ours.image_base + sec.rva, ours.image_base + sec.rva + sec.vsize
            Q = [q for q in L if lo <= q[0] < hi]
            bad += sum(1 for p, q in zip(Q, Q[1:]) if q[1] < p[1])
        out.append((bad, len(L), f))
        if one and f.split(':')[-1].lower() == one.lower():
            for v, h, s, m in L: print('%08x %08x %4d %s' % (v, h, m, s[:90]))
    if not one:
        for b, n, f in sorted(out, reverse=True):
            if b: print('%3d out of order of %3d  %s' % (b, n, f))


if __name__ == '__main__':
    main()
