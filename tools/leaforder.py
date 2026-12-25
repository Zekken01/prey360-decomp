"""Functions at another place of their file than in retail, by name: also finds leaf functions, which have no function table entry.

tools/moves.py compares the function tables and cannot see functions without a stack frame. Copies that the linker folded and
functions below 16 bytes are left out, since their names are not certain. 'place': another place in the source explains it;
'depth': our source calls something else than retail's. Usage: python tools/leaforder.py [-w (move the 'place' ones)] [files]
"""
import sys, bisect, collections
sys.path.insert(0, 'tools')
import depths as D
from sourceplace import *
import defsort, re
cov = {}
for l in open('config/coverage_all.txt'):
    q = l.split(None, 3)
    if len(q) > 3 and q[2] != 'LIB': cov.setdefault(q[3].split()[0], []).append((int(q[0], 16), int(q[1]), '(a copy)' in q[3]))


def key(k):
    s = k.split(':', 1)[-1] if ':' in k else k
    m = re.match(r'\?\?([01])(\w+)@@', s)
    if m: return m[2] + '::' + ('~' if m[1] == '1' else '') + m[2]
    m = re.match(r'\?(\w+)@(\w+)@@', s)
    if m: return m[2] + '::' + m[1]
    m = re.match(r'\?(\w+)@@Y', s)
    return m[1] if m else s


def sure(k):
    c = cov.get(k.split(':', 1)[-1] if ':' in k else k, [])
    return len(c) >= 1 and c[0][1] >= 16 and not c[0][2]


def main():
    P, Q = passes(order()); R = retail(); O = D.O; want = [a for a in sys.argv[1:] if a[0] != '-']; tot = collections.Counter()
    byf = collections.defaultdict(list)
    for k in W: byf[W[k][0]].append(k)
    def which(k, f):
        return sorted((j for j in byf[f] if key(j) == key(k) and not W[j][2]), key=lambda j: W[j][1]).index(k)
    for f in files:
        if f not in R or f not in O or want and f not in want: continue
        r = [k for k in dict.fromkeys(R[f]) if sure(k)]; o = {k: i for i, k in enumerate(dict.fromkeys(O[f]))}; r = [k for k in r if k in o]
        good = lis([o[k] for k in r]); bad = [i for i in range(len(r)) if i not in good]
        if not bad: continue
        model = lis([P[k] for k in r]); job = []; before = {}; print(f, len(bad), 'of', len(r))
        for i in bad:
            k = r[i]; a = next((r[j] for j in range(i - 1, -1, -1) if j in good), None); b = next((r[j] for j in range(i + 1, len(r)) if j in good), None)
            ok = (a is None or Q[a] <= Q[k]) and (b is None or Q[k] <= Q[b]); tot['place' if ok else 'depth'] += 1
            print('   %-5s %2d #%3d %-60s | %2d #%3d %-34s | %2d #%3d %s' % ('place' if ok else 'depth', Q[k], W[k][1], (k.split(':', 1)[-1] if ':' in k else k)[:60], Q.get(a, 0), W[a][1] if a else 0, (a or '')[:34], Q.get(b, 0), W[b][1] if b else 0, (b or '')[:34]))
            if ok:
                if a and Q[a] == Q[k]: y = before.get(a, a); job.append((key(k), which(k, f), 'before', key(y), which(y, f))); before[a] = k
                elif b and Q[b] == Q[k]: job.append((key(k), which(k, f), 'after', key(b), which(b, f)))
        if job and '-w' in sys.argv:
            for x in defsort.move(f, job): print('      ' + x)
    print(dict(tot))


main()
