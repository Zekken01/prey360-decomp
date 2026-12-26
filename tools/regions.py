"""Clone tests with a score per stretch of the function, and a map of dead tests.

    from regions import *
    rtest('symbol part', [('name', whole definition or [(old, new), ...]), ...], [retail addresses that cut the function], 'image name')

tests forms as tools/clonetest.py does, in one whole-program link, and prints structure + register differences for each stretch between
the cuts. A form that makes one stretch equal is right there even if the total gets worse, because everything else shifts with the
number of names and tests. The image stays in build/<image name>.pe and .map; rescore() reads it again with other cuts.

    nested(text, condition, k)

repeats the test 'if ( condition ) {' k more times around its block. The compiler drops such a test late, after it has numbered its
values, so it still moves the order of operands and registers. If a function becomes equal with some of them, retail's source has tests
there that leave no code (id's lines behind an earlier return, a parameter that is always the same). For measuring only: they must
never go into the source; look for the original's own lines instead. idDeviceContext::DrawText was such a case.
"""
import difflib, os, re, shutil, sys
sys.path.insert(0, 'tools')
from clonetest import *
from variants import _key, _regs, _based


def regions(I, fs, s, va, cuts):
    """(structural differences, register differences) per stretch"""
    v = int(va, 16); A = code(I, *fs[s]); B = code(pv.R, v, pv.SZ[va]); ba, bb = _based(A), _based(B)
    n = len(cuts) + 1; K, R = [0] * n, [0] * n; at = lambda p: sum(v + 4 * p >= c for c in cuts)
    for op, i, j, p, q in difflib.SequenceMatcher(None, [_key(x) for x in A], [_key(x) for x in B], False).get_opcodes():
        if op != 'equal': K[at(p)] += max(j - i, q - p); continue
        for z in range(j - i):
            x, y = A[i + z], B[p + z]
            if _regs(x) != _regs(y) or x != y and not ba[i + z] and not bb[p + z] and x[0] != 'b' and '.long' not in x: R[at(p + z)] += 1
    return K, R


def rescore(part, V, cuts, tag, sort=True, show=True):
    f = fn(part); I = pv.pe.Image('build/%s.pe' % tag)
    fs = {s: (a, z) for a, z, s in pv.map_functions(open('build/%s.map' % tag, encoding='latin1').read(), I)}
    name = re.match(r'\?(\w+)@', f.sym)[1]; by = {int(re.search(r'_k(\d{4})@', s)[1]): s for s in fs if s.startswith('?%s_k' % name)}
    rows = [(n, regions(I, fs, by[k], f.va, cuts) if k in by else None) for k, (n, _) in enumerate([('unchanged', None)] + V)]
    if sort: rows.sort(key=lambda r: sum(4 * a + b for a, b in zip(*r[1])) if r[1] else 1 << 20)
    if show:
        for n, r in rows: print('%-60s %s' % (n[:60], '  '.join('%3d+%-3d' % x for x in zip(*r)) if r else 'missing'))
    return rows


def rtest(part, V, cuts, tag='regions', sort=True, show=True):
    o = sys.stdout; sys.stdout = open(os.devnull, 'w')
    try: test({part: V})
    finally: sys.stdout = o
    for e in ('pe', 'map'): shutil.copy('build/clones.' + e, 'build/%s.%s' % (tag, e))
    return rescore(part, V, cuts, tag, sort, show)


def nested(text, condition, k):
    m = re.search(r'(?m)^(\t+)if \( ?%s ?\) \{\n' % re.escape(condition), text); end = '\n' + m[1] + '}\n'
    j = text.index(end, m.start()) + len(end)
    return text[:m.start()] + m[0] * k + text[m.start():j] + (m[1] + '}\n') * k + text[j:]
