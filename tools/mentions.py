"""Checks a source file against the order of retail's string literals, without compiling or linking.

Usage: python tools/mentions.py [-s] file.cpp ...

The compiler emits a literal where a file mentions it first, and the linker keeps one copy, in the first object of the link that has it.
So the literals of an object stand in retail in source order: function after function, statement after statement (within a statement the last
argument comes first). For each file this prints
  - the functions in retail's order, '*' in front of those that stand elsewhere in our file, with the range of their strings,
  - statements whose strings stand in another order inside a function (-s: only a count otherwise),
  - literals that our file mentions but that retail has only in a later object: retail's file does not mention them,
  - literals in the object's stretch of retail that our file does not mention at all.
A function that the linker drops counts too: its own strings are gone, but the ones it shares are where it stood.
"""
import bisect, glob, os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path.insert(0, 'tools')
import pe, cc, xdk
from strorder_lis import rising
from match import *
R = pe.Image('orig/default.pe'); S = [s for s in R.sections if s.name == '.rdata'][0]; LO = R.image_base + S.rva; D = R.read(LO, S.vsize)
TOKEN = re.compile(r'"((?:[^"\\\n]|\\.)*)"|\'(?:[^\'\\\n]|\\.)*\'|^#line (\d+) "([^"]*)"|[{};]|\n|((?:\w+::)*~?\w+)\s*\(', re.M)


def places(c):
    r, i = [], D.find(c)
    while i >= 0:
        if i % 4 == 0 and (i == 0 or D[i - 1] == 0): r.append(LO + i)
        i = D.find(c, i + 1)
    return r


def literals(f):
    """[(content, function, line, statement number)] in source order, first mentions only"""
    rc, t = xdk.run('cl', [x for x in cc.FLAGS if not x.startswith(('/Yu', '/Yc', '/Fp'))] + ['/E', os.path.abspath(f)], cwd=ROOT, timeout=120)[:2]
    t = t.replace('\r', ''); own = os.path.basename(f).lower(); depth = 0; fn = ''; cand = ''; line = 0; here = False; st = 0; out = []; seen = set(); parts = None; last = None
    for m in TOKEN.finditer(t):
        g = m[0]
        if m[1] is not None:
            try: b = m[1].encode('latin1').decode('unicode_escape').encode('latin1')
            except Exception: b = b''
            if last is not None and t[last:m.start()].strip() == '' and out and out[-1][4]: out[-1][0] += b
            else: out.append([b, (fn or '(table)') if depth else '', line, st, True, here])
            last = m.end(); continue
        if m[2]: line = int(m[2]) - 1; here = os.path.basename(m[3].replace('\\\\', '/')).lower() == own; continue
        if g == '\n': line += 1; continue
        if g == '{':
            if depth == 0: fn = cand
            depth += 1; st += 1
        elif g == '}':
            depth = max(depth - 1, 0); st += 1
            if depth == 0: cand = ''; fn = ''
        elif g == ';':
            st += 1
            if depth == 0: cand = ''
        elif m[4] and depth == 0 and not cand and m[4] not in ('__declspec', '__attribute__', 'defined'): cand = m[4]
    r = []; out.sort(key=lambda x: x[1] != '(table)')
    for b, fn, line, st, _, here in out:
        b += b'\0'
        if b in seen: continue
        seen.add(b); r.append((b, fn if here else '(header) ' + fn, 0 if fn == '(table)' else line, 0 if fn == '(table)' else st))    # tables of the file come first
    return r


def show(c): return repr(c.rstrip(b'\0').decode('latin1'))[:56]


def check(f, detail):
    L = literals(f); P = []
    for b, fn, line, st in L:
        p = places(b) if len(b) > 4 else []
        if len(p) == 1: P.append((p[0], b, fn, line, st))
    if len(P) < 3: return
    # the object's stretch: the densest rising run
    own = [p for p in P if not p[2].startswith('(header)')]
    K = sorted(own[i][0] for i in rising([p[0] for p in own])); C = [[K[0]]] if K else []
    for x in K[1:]:
        if x - C[-1][-1] > 0x900: C.append([])
        C[-1].append(x)
    if not C: return
    c = max(C, key=len); lo, hi = c[0], c[-1]; P = own
    inside = sorted(p for p in P if lo - 0x180 <= p[0] <= hi + 0x180); later = [p for p in P if p[0] > hi + 0x180]
    runs = []
    for p in inside:
        if runs and runs[-1][0] == p[2]: runs[-1][1].append(p)
        else: runs.append([p[2], [p]])
    first = [min(q[3] for q in r[1]) for r in runs]; ok = rising(first)
    # weigh by the number of strings: drop the smaller of two conflicting runs
    bad = [i for i in range(len(runs)) if i not in ok]
    print('== %s: %08x-%08x, %d strings, %d of %d stretches elsewhere' % (f, lo, hi, len(inside), len(bad), len(runs)))
    for i in bad:
        r = runs[i]; pre = next((runs[j] for j in range(i - 1, -1, -1) if j in ok), None); nxt = next((runs[j] for j in range(i + 1, len(runs)) if j in ok), None)
        print('  * %08x %-46s line %5d  %d: %s' % (r[1][0][0], r[0][-46:], first[i], len(r[1]), show(r[1][0][1])))
        print('             between %s (%d) and %s (%d)' % (pre[0] if pre else '-', first[runs.index(pre)] if pre else 0, nxt[0] if nxt else '-', first[runs.index(nxt)] if nxt else 0))
    for r in runs:
        q = r[1]; z = [x[4] for x in q]; k = rising([v * 2 for v in z]) if z != sorted(z) else None
        # equal statement numbers are fine in any order
        if k is not None:
            w = [i for i in range(1, len(z)) if z[i] < max(z[:i])]
            if w: print('  inside %s: %d strings in another order' % (r[0], len(w)))
            if detail:
                for i, x in enumerate(q): print('      %s %08x line %5d %s' % ('*' if i in w else ' ', x[0], x[3], show(x[1])))
    if later:
        print('  retail has these only in a later object:')
        for p in later: print('      %08x %-40s line %5d %s' % (p[0], p[2][-40:], p[3], show(p[1])))
    every = {x[0] for x in L}; have = {p[0] for p in P}; i = lo - LO
    while i < hi - LO:
        e = D.find(b'\0', i); s = D[i:e]
        if len(s) > 3 and all(31 < c < 127 or c in (9, 10, 13) for c in s):
            if LO + i not in have and s + b'\0' not in every: print('  not in our file: %08x %s' % (LO + i, show(s)))
        i = (e + 4) & ~3 if s else i + 4


if __name__ == '__main__':
    for f in [a for a in sys.argv[1:] if a[0] != '-']: check(f, '-s' in sys.argv)
