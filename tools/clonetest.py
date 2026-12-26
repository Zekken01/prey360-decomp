"""Test given forms of open functions as clones in one whole-program link.

    from clonetest import *
    test({'symbol part': [('name', [(old text, new text), ...]), ('other', whole definition)]})
    combos('symbol part', {'a': [(old, new)], 'b': [...]})     # every combination of these changes

Prints the score of each; see tools/cloneclimb.py for what a clone is and which functions it works for."""
import itertools, os, sys
sys.path.insert(0, 'tools')
import cloneclimb as CC
import climb
from variants import *

def fn(part):
    f = climb.Fn(next(l for l in open('config/open.txt') if part in l.split()[-1])); f.decl = CC.declaration(f); return f

def made(f, e):
    if isinstance(e, str): return e
    t = f.old
    for o, n in e:
        if t.count(o) != 1: raise SystemExit('%s: %d times: %r' % (f.sym[:40], t.count(o), o[:70]))
        t = t.replace(o, n)
    return t

def test(X, best=None, quiet=False):
    F = {p: fn(p) for p in X}; d = 'build/ctest%d' % os.getpid(); os.makedirs(d); pv.tree(d)
    import glob, shutil
    for g in glob.glob('build/xdksamples/*'):
        os.makedirs(d + '/build/xdksamples', exist_ok=True); os.link(g, d + '/' + g.replace('\\', '/'))
    try: R, O = CC.link(d, [(F[p], [F[p].old] + [made(F[p], e) for _, e in V]) for p, V in X.items()])
    finally:
        for e in ('pe', 'map'):  # the last link stays for a look at the code: show()
            if os.path.exists(d + '/t.' + e): shutil.copy(d + '/t.' + e, 'build/clones.' + e)
        shutil.rmtree(d, ignore_errors=True)
    out = {}
    for p, V in X.items():
        L = R.get(F[p]) or [None] * (len(V) + 1); print('== %s  original %s, clone %s' % (p, O.get(F[p]), L[0]))
        rows = [(climb.value(r or ''), i, n, r) for i, ((n, _), r) in enumerate(zip(V, L[1:]))]
        for v, i, n, r in (sorted(rows)[:best] if best else rows): print('   %-60s %s' % (n[:60], r))
        out[p] = {n: r for _, _, n, r in rows}
    sys.stdout.flush(); return out

def combos(part, E, best=30, most=None):
    f = fn(part); V = []
    for k in range(1, (most or len(E)) + 1):
        for c in itertools.combinations(E, k):
            try: V.append((' '.join(c), made(f, [x for n in c for x in E[n]])))
            except SystemExit: pass
    return {part: V}, best

def show(part, k, a=0, n=60):
    """the code of clone k of the last test beside retail's (0 is the unchanged one)"""
    f = fn(part); I = pv.pe.Image('build/clones.pe'); fs = {s: (x, z) for x, z, s in pv.map_functions(open('build/clones.map', encoding='latin1').read(), I)}
    s = next(s for s in fs if '_k%04d@' % k in s); A = code(I, *fs[s]); B = code(pv.R, int(f.va, 16), pv.SZ[f.va])
    for i in range(a, min(a + n, max(len(A), len(B)))): print('%4x  %-36s| %s' % (4 * i, A[i] if i < len(A) else '', B[i] if i < len(B) else ''))
