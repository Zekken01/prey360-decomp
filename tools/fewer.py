"""Natural edits that take named assignments out of a function (see tools/localshift.py for why their number matters).

For every function given it collects small rewrites that do not change the meaning: a local that is used once is replaced by its
value, and an initial value that is overwritten before it is read is dropped. The n-th rewrite of every function goes into the
n-th whole-program link, so many functions are tried at once.

A variable declared in several scopes is also tried as one shared variable.

Usage: python tools/fewer.py <src.cpp> '<start of the function>' '<symbol prefix>' [the next three ...] [-j jobs]
"""
import os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path.insert(0, 'tools')

DECL = re.compile(r'^([\t ]+)((?:const |unsigned |signed )*[A-Za-z_]\w*(?:::\w+)?(?:<[^;=]*>)?[ \t*&]+)(\w+) = ([^;\n]+);[^\n]*\n', re.M)


def candidates(b):
    """[(name, [(old, new)])] of one function body"""
    out = []
    for m in DECL.finditer(b):
        ind, typ, name, val = m[1], m[2], m[3], m[4]
        if typ.strip() in ('return', 'else', 'delete', 'goto') or 'static' in typ: continue
        # the scope of the variable ends where the indentation goes below its own
        rest = b[m.end():]; end = len(rest)
        for q in re.finditer(r'^([\t ]*)(\S)', rest, re.M):
            if len(q[1].expandtabs(4)) < len(ind.expandtabs(4)) and q[2] != '#': end = q.start(); break
        scope = rest[:end]; uses = [u for u in re.finditer(r'(?<![\w.>])' + name + r'\b', scope)]
        writes = [u for u in uses if re.match(r'\s*([-+*/|&^]?=(?!=)|\+\+|--)', scope[u.end():]) or scope[:u.start()].endswith(('++', '--', '&'))]
        if len(uses) == 1 and not writes:
            u = uses[0]; v = val if re.match(r'^[\w.>:()\[\]-]+$', val) else '( ' + val + ' )'
            new = scope[:u.start()] + v + scope[u.end():]
            out.append(('inline ' + name, [(b, b[:m.start()] + new + rest[end:])]))
        if writes and re.match(r'^(0|NULL|false|-1|0\.0f|"")$', val.strip()) and '*' not in typ + ' ':
            out.append(('no init ' + name, [(b, b[:m.start()] + ind + typ + name + ';\n' + rest)]))
    # the same for buffers and variables without an initial value: these live in memory, and only such variables count
    mem = {}
    for m in re.finditer(r'^[\t ]+((?:unsigned |const )*[A-Za-z_]\w*[ \t]+)(\w+)((?:\[[^\]\n]*\])*);[^\n]*\n', b, re.M):
        t = m[1].strip()
        if t not in ('return', 'goto', 'delete', 'break', 'continue', 'else', 'idStr', 'idDict', 'idStrList'): mem.setdefault((t, m[2], m[3]), []).append(m)
    for (t, name, dim), L in mem.items():
        if len(L) < 2: continue
        x = b
        for m in reversed(L): x = x[:m.start()] + x[m.end():]
        k = re.search(r'\{[^\n]*\n', b).end()
        out.append(('share %s %s%s x%d' % (t, name, dim, len(L)), [(b, x[:k] + '\t%s %s%s;\n' % (t, name, dim) + x[k:])]))
    # one variable for several scopes: the declarations become assignments, the variable goes to the top of the function
    names = {}
    for m in re.finditer(r'(?:^[\t ]+|for \( )((?:const |unsigned )*[A-Za-z_]\w*(?:[ \t]*\*+[ \t]*|[ \t]+))(\w+) = ', b, re.M):
        if m[1].split()[0] not in ('return', 'else', 'static', 'delete') and '&' not in m[1]:
            names.setdefault((m[1].strip(), m[2]), []).append(m)
    top = re.search(r'\{[^\n]*\n', b).end()
    for (typ, name), L in names.items():
        if len(L) < 2 or re.search(r'^\t' + re.escape(typ) + r'\s*' + name + r'\b', b, re.M) and '\t%s' % typ in b[top:top + 400]: continue
        x = b
        for m in reversed(L): x = x[:m.start(1)] + x[m.start(2):]
        out.append(('share %s %s x%d' % (typ, name, len(L)), [(b, x[:top] + '\t%s%s%s;\n' % (typ, '' if typ.endswith('*') else ' ', name) + x[top:])]))
    return out


def main():
    from variants import src, ALL, T
    import pv
    a = sys.argv[1:]; jobs = 4; only = None
    if '-only' in a: k = a.index('-only'); only = a[k + 1]; del a[k:k + 2]
    if '-j' in a: k = a.index('-j'); jobs = int(a[k + 1]); del a[k:k + 2]
    OPEN = {l.split()[-1]: l.split()[2] for l in open('config/open.txt')}; F = []
    for f, h, s in zip(a[::3], a[1::3], a[2::3]):
        c = src(f); i = c.index(h); b = c[i:c.index('\n}\n', i) + 3]; sym = next(k for k in OPEN if k.startswith(s))
        C = [x for x in candidates(b) if not only or re.search(only, x[0])]; F.append((f, sym, OPEN[sym], b, C)); print(sym[:50], len(C), 'rewrites')
    files = list(dict.fromkeys(x[0] for x in F)); V = [('base', {files[0]: []})]
    for n in range(max(len(x[4]) for x in F)):
        d = {}
        for f, _, _, b, C in F:
            if n < len(C): d.setdefault(f, []).extend(C[n][1])
        V.append((str(n), d))
    pv.diff = T; pv.REF = True
    R = pv.run(files, ','.join(x for x in ALL if x not in files), [(x[1], x[2]) for x in F], V, jobs=jobs, export=False, show=0, quiet=True)
    R = {n: r.split(' ') for n, r in R}
    for i, (f, sym, va, b, C) in enumerate(F):
        base = R['base'][i]; print('==', sym[:60], base)
        for n, (name, _) in enumerate(C):
            r = R[str(n)]
            if len(r) != len(F): print('   %-30s did not build' % name)
            else: print('   %-30s %s' % (name, r[i] if r[i] != base else '='))
    sys.stdout.flush()


if __name__ == '__main__':
    main()
