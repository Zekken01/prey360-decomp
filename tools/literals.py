"""Compare the strings and float constants that placed functions refer to, all of them, in order.

match.py masks addresses, so a function can be MASKED with another text in it. audit.py reports only the first difference and
needs votes; this walks each function that is equal in the retail-like link beside its retail counterpart and prints every
string or constant whose content differs.

Usage: python tools/literals.py [symbol text ...]
"""
import re, struct, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe
from match import ORIG
from findcode import map_functions

LOADS = {48: ('>f', 4), 50: ('>d', 8)}


def text(I, t):
    """the printable string at t; None if there is none"""
    try: b = I.read(t, 200)
    except Exception: return None
    s = b.split(b'\0')[0]
    return s if s and all(32 <= c < 127 or c in (9, 10, 13) for c in s) else None


def main():
    names = sys.argv[1:]
    R = pe.Image(ORIG); W = pe.Image('build/snap/all_ref.pe'); S = lambda x: x - 0x10000 if x & 0x8000 else x
    at = {x: (a, z) for a, z, x in map_functions(open('build/snap/all_ref.map', encoding='latin1').read(), W)}
    data = sorted((int(q[2], 16), q[1]) for q in (l.split() for l in open('build/snap/all_ref.map', encoding='latin1')) if len(q) > 3 and re.match(r'\d{4}:', q[0]) and q[1].startswith(('??_C@', '__real@')))
    kind = {a: n for a, n in data}
    bad = 0
    for l in open('config/match_all.txt'):
        q = l.split(None, 3)
        if q[0] not in ('EXACT', 'MASKED'): continue
        va, s = int(q[1], 16), q[3].strip()
        if s not in at or (names and not any(n in s for n in names)): continue
        a, z = at[s]; n = min(z, int(q[2])) & ~3
        try: o, r = struct.unpack('>%dI' % (n // 4), W.read(a, n)), struct.unpack('>%dI' % (n // 4), R.read(va, n))
        except Exception: continue
        if any(x >> 26 != y >> 26 for x, y in zip(o, r)): continue      # not placed by this link
        hi = {}; out = []
        for i, (x, y) in enumerate(zip(o, r)):
            op, d, ra = x >> 26, x >> 21 & 31, x >> 16 & 31
            if op == 15 and ra == 0 and y >> 16 & 31 == 0: hi[d] = (x << 16 & 0xffffffff, y << 16 & 0xffffffff); continue
            if ra in hi and ra:
                p = (hi[ra][0] + S(x & 0xffff)) & 0xffffffff; t = (hi[ra][1] + S(y & 0xffff)) & 0xffffffff
                if p in kind:
                    if op == 14 and kind[p].startswith('??_C@'):
                        u, v = text(W, p), text(R, t)
                        if u and u != v: out.append((4 * i, u, v))
                    elif op in LOADS and kind[p].startswith('__real@'):
                        f, k = LOADS[op]; u, v = W.read(p, k), R.read(t, k)
                        if u != v: out.append((4 * i, struct.unpack(f, u)[0], struct.unpack(f, v)[0]))
            if op == 18 and x & 1: hi = {k: v for k, v in hi.items() if k > 13}
            elif d in hi and op in (14, 31, 32, 34, 40, 42, 21): hi.pop(d)
        if out:
            bad += 1; print('%08x %s' % (va, s[:110]))
            for i, u, v in out: print('    +%x ours %r retail %r' % (i, u, v))
    print(bad, 'functions')


if __name__ == '__main__':
    main()
