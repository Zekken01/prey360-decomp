"""Compare the event callback tables of all classes (CLASS_DECLARATION ... EVENT( event, function )) with retail's.

The tables are data, so no function comparison sees a missing, extra or misplaced EVENT line. Entries are 8 bytes here
(event, function) and end with a null pair. Functions are compared by name (config/coverage_all.txt), events by position.

Usage: python tools/eventtable.py [-v]
"""
import os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe
from match import ORIG
from findcode import map_functions

LINK = 'build/snap/all_ref'
S = lambda x: x - 0x10000 if x & 0x8000 else x


def addresses(I, a, n):
    """addresses formed with lis + addi, in order"""
    hi = {}; out = []
    for i in range(0, n, 4):
        x = struct.unpack('>I', I.read(a + i, 4))[0]; op, d, ra = x >> 26, x >> 21 & 31, x >> 16 & 31
        if op == 15 and ra == 0: hi[d] = (x << 16) & 0xffffffff
        elif op == 14 and ra in hi: out.append((hi[ra] + S(x & 0xffff)) & 0xffffffff)
    return out


def table(I, t, code):
    out = []
    for i in range(400):
        try: e, f = struct.unpack('>II', I.read(t + 8 * i, 8))
        except Exception: return None
        if e == 0 and f == 0: return out
        if not code[0] <= f < code[1]: return None
        out.append((e, f))


def main():
    R = pe.Image(ORIG); W = pe.Image(LINK + '.pe'); text = open(LINK + '.map', encoding='latin1').read()
    at = {x: (a, z) for a, z, x in map_functions(text, W)}
    ours = {}; code = [a for a, z, x in map_functions(text, W)]
    for l in text.split('\n'):
        q = l.split()
        if len(q) > 3 and re.match(r'[0-9a-f]{4}:[0-9a-f]{8}$', q[0]) and re.match(r'[0-9a-f]{8}$', q[2]): ours.setdefault(int(q[2], 16), []).append(q[1])
    retail = {int(q[0], 16): re.sub(r' \(.*', '', q[3].strip()) for q in (l.split(None, 3) for l in open('config/coverage_all.txt'))}
    n = bad = 0
    for l in open('config/match_all.txt'):
        q = l.split(None, 3); s = q[3].strip()
        if q[0] not in ('EXACT', 'MASKED') or not s.startswith('??__E?Type@') or s not in at: continue
        a, z = at[s]; A, B = addresses(W, a, z), addresses(R, int(q[1], 16), z)
        for x, y in zip(A, B):
            t, u = table(W, x, (min(code), max(code) + 1)), table(R, y, (0x82120000, 0x82940000))
            if t is None and u is None or t == [] and u == []: continue
            n += 1
            f = [ours.get(e[1], ['?']) for e in t or []]; g = [retail.get(e[1], '?') for e in u or []]
            if len(f) != len(g): bad += 1; print('%s: %d entries, retail %d' % (s[10:60], len(f), len(g)))
            for i, (v, w) in enumerate(zip(f, g)):
                if w not in v and w not in ('?', '-') and '-v' in sys.argv: print('  %s [%d] ours %s retail %s' % (s[10:50], i, v[0][:60], w[:60]))
    print(n, 'tables,', bad, 'with another length')


if __name__ == '__main__':
    main()
