"""Search declaration scopes: move each local variable of a function between its block and the top of the function.

Where a variable is declared decides the operand order of indexed loads, stores and adds, and changes nothing else, so
this finds the fix for a function whose only differences are swapped operands.

Usage: python tools/scope.py <src.cpp> '<start of the definition>' '<symbol>' <retail va> [-c <regex of companions>] [-j jobs] [-r rounds]

Edits tried: hoist `T x = e;` to the top (uninitialised, assigned in place), one at a time and all of one name;
`for ( i = ...` with an outer `int i;` to `for ( int i = ...` and back, for each loop and for all; swap two neighbouring
declarations at the top. The best result of a round is the start of the next. The source file is not changed; the best
body is written to build/scope_<va>.txt.
"""
import os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path.insert(0, 'build'); sys.path.insert(0, 'tools')
TYPE = r'(?:const\s+)?(?:unsigned\s+)?[A-Za-z_][\w:]*(?:<[^;=()]*>)?(?:\s*\*+|\s)\s*\*?'
SKIP = ('return', 'delete', 'else', 'goto', 'case', 'new', 'throw', 'static', 'const char', 'using')


def edits(b):
    """(name, new body) for every single edit of the body"""
    out = []
    o = b.index('{') + 2
    top = lambda x, d: x[:o] + '\t' + d + '\n' + x[o:]
    names = {}
    for m in re.finditer(r'^(\t+)(' + TYPE + r')(\w+) = ([^\n]*;)$', b, re.M):
        t = m[2].strip()
        if t.split()[0] in SKIP or m.start() < o or '&' in t:
            continue
        names.setdefault((t, m[3]), []).append(m)
    for (t, n), ms in names.items():
        decl = t + (' ' if not t.endswith('*') else ' ') + n + ';'
        depth = [len(m[1]) for m in ms]
        def hoist(sel):
            x = b
            for m in reversed(sel):
                x = x[:m.start()] + m[1] + n + ' = ' + m[4] + x[m.end():]
            return top(x, decl)
        if re.search(r'^\t%s\s*\*?\s*%s;$' % (re.escape(t.rstrip('* ')), n), b, re.M):
            continue
        out.append(('hoist %s' % n, hoist(ms)))
        if len(ms) > 1:
            for k, m in enumerate(ms):
                if depth[k] > 1:
                    x = b[:m.start()] + m[1] + n + ' = ' + m[4] + b[m.end():]
                    out.append(('hoist %s #%d' % (n, k), top(x, decl)))
    for v in ('i', 'j', 'k', 'n', 'c'):
        loc = list(re.finditer(r'for \( int %s = ' % v, b)); out_ = list(re.finditer(r'for \( %s = ' % v, b))
        d = re.search(r'^\t+int\s+([^;\n]*\b%s\b[^;\n]*);\n' % v, b, re.M)
        if loc and not out_ and not d:
            out.append(('for %s out' % v, top(b.replace('for ( int %s = ' % v, 'for ( %s = ' % v), 'int %s;' % v)))
        for k, m in enumerate(out_):
            out.append(('for %s #%d in' % (v, k), b[:m.start()] + 'for ( int %s = ' % v + b[m.end():]))
        if out_ and d:
            out.append(('for %s in' % v, b.replace('for ( %s = ' % v, 'for ( int %s = ' % v)))
        if loc and d:
            for k, m in enumerate(loc):
                out.append(('for %s #%d out' % (v, k), b[:m.start()] + 'for ( %s = ' % v + b[m.end():]))
    L = [(m.start(), m.end()) for m in re.finditer(r'^\t[^\n;=()]*;\n', b, re.M) if re.match(r'\t' + TYPE + r'[\w\[\], *]+;\n$', b[m.start():m.end()])]
    for (a0, a1), (b0, b1) in zip(L, L[1:]):
        if a1 == b0:
            out.append(('swap ' + b[a0:a1].strip() + ' ' + b[b0:b1].strip(), b[:a0] + b[b0:b1] + b[a0:a1] + b[b1:]))
    seen = set(); r = []
    for n, x in out:
        if x not in seen and x != b:
            seen.add(x); r.append((n, x))
    return r


def main():
    a = sys.argv[1:]; opt = {'-c': 'src/idLib|src/venom|src/framework', '-j': '5', '-r': '4'}
    for k in list(opt):
        if k in a:
            i = a.index(k); opt[k] = a[i + 1]; del a[i:i + 2]
    f, head, sym, va = a[:4]
    import wide, pv
    wide.full()
    raw = wide.src(f); i = raw.index(head); body = raw[i:raw.index('\n}', i) + 2]
    comps = ','.join(x for x in wide.ALL if re.search(opt['-c'], x) and x != f)
    def run(vs):
        r = pv.run(f, comps, [(sym, va)], vs, jobs=int(opt['-j']), quiet=True)
        def key(t):
            m = re.match(r'(\d+)\+(\d+)r', t); return (int(m[1]) * 3 + int(m[2])) if m else 9999
        return [(key(t), n, t) for n, t in r]
    s = run([('base', [])])[0]; best, cur = s[0], body; print('base', s[2], flush=True); path = []
    for _ in range(int(opt['-r'])):
        E = dict(edits(cur)); r = sorted(run([(n, [(body, x)]) for n, x in E.items()]))
        for k, n, t in r[:6]:
            print('   %-40s %s' % (n, t[:60]), flush=True)
        if not r or r[0][0] >= best:
            break
        best, n, t = r[0]; cur = E[n]; path.append(n); print('->', n, t, flush=True)
        if best == 0:
            break
    print('best', best, path); open('build/scope_%s.txt' % va, 'w', encoding='latin1').write(cur)


if __name__ == '__main__':
    main()
