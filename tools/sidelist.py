"""Functions of one object in the order of the code section, retail beside ours, with their places in our file.

Usage: python tools/sidelist.py [link base] file.cpp ...

The linker walks a file from its last definition to its first, again and again, and emits a function once everything it calls is done.
So the places fall within a pass; a rise is the start of the next pass ('----'). '<' or '>' marks functions that stand elsewhere.
"""
import os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path.insert(0, 'tools')
from strorder_lis import rising
from order06 import chunks

args = sys.argv[1:]; base = args.pop(0) if args and not args[0].endswith('.cpp') else 'build/snap/all_ref'
RET = {}
for l in open('config/coverage_all.txt'):
    q = l.split(None, 3)
    if len(q) == 4 and q[2] != 'LIB':
        for s in q[3].split(): RET.setdefault(s.split(':')[-1], int(q[0], 16))
MAP = {}
for l in open(base + '.map', encoding='latin1'):
    m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+f\s+(?:i\s+)?(\S+)\s*$', l)
    if m: MAP.setdefault(m[3].lower(), {}).setdefault(m[1], int(m[2], 16))


def plain(s):
    m = re.match(r'\?\?([01])(\w+)@@', s)
    if m: return m[2] + '::' + ('~' if m[1] == '1' else '') + m[2]
    m = re.match(r'\?(\w+)@(?:(\w+)@)?@', s)
    return (m[2] + '::' if m and m[2] else '') + m[1] if m else s


for f in args:
    obj = os.path.basename(f)[:-4].lower() + '.obj'; F = MAP.get(obj, {})
    t = open(f, encoding='latin1', newline='').read().replace('\r', ''); place = {}
    for i, (k, s, e) in enumerate(chunks(t)): place.setdefault(k.split('#')[0], i + 1)
    names = [s for s in F if s in RET and plain(s) in place]; A = sorted(names, key=lambda s: RET[s]); B = sorted(names, key=lambda s: F[s])
    pos = {s: i for i, s in enumerate(B)}; keep = rising([pos[s] for s in A]); bad = {s for i, s in enumerate(A) if i not in keep}
    print('== %s: %d of %d elsewhere' % (f, len(bad), len(A)))
    if '-q' in sys.argv: continue
    def col(L):
        r = []; last = 1 << 30
        for s in L:
            p = place[plain(s)]
            if s in bad: r.append('* %4d %s' % (p, plain(s)[-34:])); continue
            if p > last: r.append('----')
            r.append('  %4d %s' % (p, plain(s)[-34:])); last = p
        return r
    X, Y = col(A), col(B)
    for i in range(max(len(X), len(Y))): print('%-44s | %s' % (X[i] if i < len(X) else '', Y[i] if i < len(Y) else ''))
