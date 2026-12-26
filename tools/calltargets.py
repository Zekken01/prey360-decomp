"""Checks the targets of calls in functions that count as equal: byte comparison masks them, so a wrong callee does not show.

Usage: python tools/calltargets.py [link base]    (default build/snap/all_ref)

Every equal function pairs its calls with retail's. A retail address that is called under two of our names, or a name of ours that goes to two
retail addresses, is a wrong call in the smaller group: memset where retail calls XMemSet, for example. Prints those groups with their
functions, the open functions too. tools/audit.py compares calls between functions that are placed; this one needs no placement, so it
also sees the libraries. Functions the linker folded into one, or that stand several times in the image, appear without being wrong.
"""
import collections, re, struct, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe
from match import ORIG, ROOT
from findcode import map_functions
os.chdir(ROOT)

def main():
    base = sys.argv[1] if len(sys.argv) > 1 else 'build/snap/all_ref'
    R = pe.Image(ORIG); I = pe.Image(base + '.pe'); text = open(base + '.map', encoding='latin1').read(); fs = {s: (a, z) for a, z, s in map_functions(text, I)}
    names = {}
    for l in text.split('\n'):
        q = l.split()
        if len(q) > 3 and re.fullmatch('[0-9a-f]{8}', q[2]) and ':' in q[0]: names.setdefault(int(q[2], 16), []).append(q[1])
    rows = [(int(q[1], 16), q[-1]) for q in (l.split() for l in open('config/match_all.txt', encoding='latin1')) if q[0] in ('MASKED', 'EXACT')]
    rows += [(int(q[2], 16), q[-1]) for q in (l.split() for l in open('config/open.txt')) if q[0] == '0' and q[3].split('/')[0] == q[3].split('/')[1]]
    to = collections.defaultdict(lambda: collections.defaultdict(list)); back = collections.defaultdict(lambda: collections.defaultdict(list))
    def target(w, a):
        if w >> 26 != 18 or not w & 1: return None
        o = w & 0x3fffffc; return a + (o - 0x4000000 if o & 0x2000000 else o)
    for va, s in rows:
        if s not in fs: continue
        a, z = fs[s]; x = I.read(a, z); y = R.read(va, z)
        for i in range(0, min(len(x), len(y)) - 3, 4):
            t = target(struct.unpack('>I', x[i:i + 4])[0], a + i); u = target(struct.unpack('>I', y[i:i + 4])[0], va + i)
            if t and u: to[u][t].append((s, i)); back[t][u].append((s, i))
    seen = set()
    for D, kind in ((to, 'retail address %08x is called as'), (back, 'our %s goes to')):
        for k, g in sorted(D.items(), key=lambda z: -sum(map(len, z[1].values()))):
            if len(g) < 2: continue
            nm = lambda t: names.get(t, ['%08x' % t])[0]
            print(kind % (k if D is to else nm(k)))
            for t, L in sorted(g.items(), key=lambda z: -len(z[1])):
                print('   %5d  %-60s %s' % (len(L), nm(t)[:60] if D is to else '%08x' % t, ' '.join('%s+%x' % (s[:44], i) for s, i in L[:3]) if len(L) < 40 else ''))

if __name__ == '__main__': main()
