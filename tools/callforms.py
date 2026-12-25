"""Toggle equivalent call forms in open functions, one place at a time, and report what comes closer to retail.

An inlined wrapper leaves its parameters behind as variables: `text += a` is one inlined call deeper than `text.Append( a )`.
The code is the same, but the number of variables is not, and that number decides register choice and operand order later in the
function (idWindow::HandleEvent went from 2+13 to 0+2 with one such change). Forms that are tried:

    a += b;            <->  a.Append( b );
    x.c_str()          <->  x
    idStr s = v;       <->  idStr s( v );  <->  idStr s; s = v;
    !idStr::Icmp( a, b )  <->  idStr::Icmp( a, b ) == 0
    x.Icmp( b )        <->  idStr::Icmp( x, b )
    v.x                <->  v[0]          (the access through operator[] goes through a reference)
    x.Clear();         <->  x = "";
    T v = e;           ->   v used directly when it is used once (inline=1)

Usage: python tools/callforms.py [-t text in the symbol] [-j jobs] [-pairs (then combine the best sites in pairs)] [-climb (apply the best change, repeat)]
       python tools/callforms.py -whole [-climb] [-limit places per function]: the functions without a small link, in whole-program links
The first form needs a small link for the function (config/context.txt).
"""
import os, re, sys, time
sys.path.insert(0, 'tools')
from variants import *
import context


def body(f, sym):
    m = re.match(r'\?\??(\w+)@(\w+)@@', sym)
    t = src(f)
    if m: heads = ['%s::%s(' % (m[2], m[1])]
    else:
        m = re.match(r'\?(\w+)@@Y', sym)
        if not m: return None
        heads = [' %s(' % m[1], ' *%s(' % m[1]]
    for h in heads:
        i = -1
        while True:
            i = t.find(h, i + 1)
            if i < 0: break
            a = t.rfind('\n', 0, i) + 1
            if t[a] in ' \t/': continue
            z = t.find('\n}', i); o = t.find('{', i); s = t.find(';', i)
            if o < 0 or 0 < s < o: continue
            return t[a:z + 3]
    return None


ARG = r'((?:[^()\n;]|\([^()\n]*\)|\((?:[^()\n]|\([^()\n]*\))*\))+)'


def sites(b):
    """(name, new body) for every single change"""
    out = []

    def every(rx, new, name):
        for m in re.finditer(rx, b):
            n = new(m)
            if n is not None and n != m[0]:
                out.append(('%s@%d:%d' % (name, b[:m.start()].count('\n'), m.start() - b.rfind('\n', 0, m.start())), (m.start(), m.end(), n)))
    every(r'(?m)^(\s*)([\w\[\]\.\->() ]*?[\w\])]) \+= ([^\n]+);$', lambda m: '%s%s.Append( %s );' % (m[1], m[2], m[3]), 'Append')
    every(r'([\w\]\)])\.Append\( ' + ARG + r' \);', lambda m: '%s += %s;' % (m[1], m[2]), '+=')
    every(r'\.c_str\(\)', lambda m: '', 'no c_str')
    every(r'(?m)^(\s*)idStr (\w+) = ([^\n]+);$', lambda m: '%sidStr %s( %s );' % m.groups(), 'ctor')
    every(r'(?m)^(\s*)idStr (\w+) = ([^\n]+);$', lambda m: '%sidStr %s;\n%s%s = %s;' % (m[1], m[2], m[1].lstrip('\n'), m[2], m[3]), 'assign')
    every(r'(?m)^(\s*)idStr (\w+)\( ([^\n]+) \);$', lambda m: '%sidStr %s = %s;' % m.groups(), '= init')
    every(r'!idStr::(I?[Cc]mpn?)\( ' + ARG + r' \)', lambda m: 'idStr::%s( %s ) == 0' % (m[1], m[2]), '== 0')
    every(r'(\w+)\.Icmp\( ' + ARG + r' \)', lambda m: None if m[1] == 'idStr' else 'idStr::Icmp( %s, %s )' % (m[1], m[2]), 'static Icmp')
    every(r'idStr::Icmp\( (\w+), ' + ARG + r' \)', lambda m: '%s.Icmp( %s )' % (m[1], m[2]), 'member Icmp')
    every(r'\b(\w+)\.Clear\(\);', lambda m: '%s = "";' % m[1], '= ""')
    every(r'\b(\w+) = "";', lambda m: '%s.Clear();' % m[1], 'Clear')
    every(r'\.Num\(\) == 0', lambda m: '.Num() < 1', 'Num')
    # components: v.x <-> v[0], one place, one line, the whole function
    IX = r'\.([xyz])\b(?!\s*[\[(])'; NX = r'(?<=[\w\])])\[ ?([012]) ?\](?!\s*[\[(.])'
    ix = lambda m: '[%d]' % 'xyz'.index(m[1]); nx = lambda m: '.' + 'xyz'[int(m[1])]
    every(IX, ix, '[i]'); every(NX, nx, '.x')
    for k, l in enumerate(b.split('\n')):
        a = sum(len(x) + 1 for x in b.split('\n')[:k])
        for rx, fn, nm in ((IX, ix, '[i]'), (NX, nx, '.x')):
            if len(re.findall(rx, l)) > 1: out.append(('%s line@%d' % (nm, k), (a, a + len(l), re.sub(rx, fn, l))))
    for rx, fn, nm in ((IX, ix, '[i]'), (NX, nx, '.x')):
        if len(re.findall(rx, b)) > 1: out.append((nm + ' all', (0, len(b), re.sub(rx, fn, b))))
    # a variable that is used once, written out; and the other way round for call arguments
    for m in re.finditer(r'(?m)^\s*(?:const )?[\w:]+ \*?(\w+) = ([^\n;]+);\n', b):
        uses = [u for u in re.finditer(r'\b%s\b' % m[1], b) if u.start() >= m.end()]
        if len(uses) == 1:
            out.append(('inline %s@%d' % (m[1], b[:m.start()].count('\n')), (m.start(), uses[0].end(), b[m.end():uses[0].start()] + ('( %s )' % m[2] if ' ' in m[2] and not re.match(r'[\w:.>-]+\( .* \)$', m[2]) else m[2]))))
    return out


def find_file(sym):
    import subprocess
    files = [l.strip() for n in ('idlib', 'game', 'engine') for l in open('config/files_%s.txt' % n) if l.strip().startswith('src/')]
    name = re.match(r'\?\??(\w+)', sym)[1]
    for f in files:
        if name + '(' in open(f, encoding='latin1').read() and body(f, sym): return f


def whole(rows, jobs, limit):
    """variants of functions that have no small link, all in the same whole-program links"""
    E = []
    for sym in rows:
        f = find_file(sym); b = body(f, sym) if f else None
        S = sites(b) if b else []
        if not S: print('nothing to try:', sym[:80]); continue
        S.sort(key=lambda x: not x[0].startswith(('[i]', '.x', 'Append', '+=', 'assign', '= init', 'ctor')))
        E.append((sym, f, [(n, [(b, apply(b, [e]))]) for n, e in S[:limit]]))
    print(len(E), 'functions,', max(len(v) for *_, v in E), 'links', flush=True)
    multi(E, jobs=jobs)


def whole_climb(rows, jobs, limit, rounds):
    """climb() for functions without a small link: every link tests one variant of each function"""
    import io, contextlib
    state = {}
    for sym in rows:
        f = find_file(sym); b = body(f, sym) if f else None
        if b and sites(b): state[sym] = [f, b, b, None, '', {b}]   # file, text in the file, best text, best value, changes, seen
    for k in range(rounds):
        E, at = [], {}
        for sym, (f, orig, best, v, h, seen) in state.items():
            V = []
            for n, e in sorted(sites(best), key=lambda x: not x[0].startswith(('[i]', '.x', 'Append', '+='))):
                y = apply(best, [e])
                if y in seen or len(V) >= limit: continue
                seen.add(y); m = '%d %s' % (len(V), n); V.append((m, [(orig, y)])); at[sym, m] = (y, h + ' ' + n)
            if V: E.append((sym, f, V))
        if not E: break
        with contextlib.redirect_stdout(io.StringIO()): R = multi(E, jobs=jobs)
        print('round %d' % (k + 1), flush=True); more = False
        for sym, st in state.items():
            if st[3] is None: st[3] = value(R.get((sym, 'base'), ''))
            c = sorted((value(r), at[s, n][1], r, at[s, n][0]) for (s, n), r in R.items() if s == sym and n != 'base')
            if c and c[0][0] < st[3]:
                st[2], st[3], st[4] = c[0][3], c[0][0], c[0][1]; more = True
                print('   %-60s %s %s' % (sym[:60], c[0][2], c[0][1]), flush=True)
                name = 'build/climb/' + re.sub(r'\W+', '_', sym)[:60] + '.txt'; os.makedirs('build/climb', exist_ok=True); open(name, 'w').write(st[2])
            elif c: print('   %-60s stays at %d, next best %s %s' % (sym[:60], st[3], c[0][2], c[0][1][-40:]), flush=True)
        if not more: break


def apply(b, L):
    for a, z, n in sorted(L, reverse=True): b = b[:a] + n + b[z:]
    return b


def value(r):
    m = re.match(r'(\d+)\+(\d+)r', r)
    return 4 * int(m[1]) + int(m[2]) if m else 99999


def climb(sym, b, jobs, beam=3, rounds=12):
    """apply the best single change again and again, from the best few versions"""
    from itertools import islice
    pool = [(value(dict(quick(sym, [('base', [])], 1, quiet=True))['base']), b, '')]; seen = {b}
    print('== %s  %d' % (sym[:70], pool[0][0]), flush=True)
    for k in range(rounds):
        V, at = [], {}
        for v, x, h in pool:
            for n, e in sites(x):
                y = apply(x, [e])
                if y in seen: continue
                seen.add(y); m = '%d %s' % (len(V), n); V.append((m, [(b, y)])); at[m] = (y, h + ' ' + n)
        if not V: break
        R = [(value(q[1]), at[q[0]][0], at[q[0]][1], q[1]) for q in quick(sym, V, jobs, quiet=True)]
        R.sort(key=lambda q: q[0]); best = pool[0][0]
        new = [q[:3] for q in R if q[0] < 99999][:beam]
        if R: print('   round %d: %s %s' % (k + 1, R[0][3], R[0][2]), flush=True)
        pool = sorted(pool + new, key=lambda q: q[0])[:beam]
        if pool[0][0] == best or best == 0 or pool[0][0] == 0: break
    os.makedirs('build/climb', exist_ok=True)
    name = 'build/climb/' + re.sub(r'\W+', '_', sym)[:60] + '.txt'
    open(name, 'w').write(pool[0][1]); print('   best %d in %s' % (pool[0][0], name), flush=True)


def main():
    a = sys.argv[1:]; opt = lambda k, d: a[a.index(k) + 1] if k in a else d
    want, jobs = opt('-t', ''), int(opt('-j', '6'))
    left = {l.split()[-1] for l in open('config/open.txt')}
    if '-whole' in a:
        small = {l.split()[0] for l in open('config/context.txt')}
        rows = [s for s in (l.split()[-1] for l in open('config/open.txt')) if s not in small and any(w in s for w in want.split('|'))]
        if '-climb' in a: return whole_climb(rows, jobs, int(opt('-limit', '40')), int(opt('-rounds', '4')))
        return whole(rows, jobs, int(opt('-limit', '24')))
    for l in open('config/context.txt'):
        q = l.split()
        if q[0] not in left or want not in q[0] or q[1].startswith('build/'): continue
        b = body(q[1], q[0])
        if not b: print('no source text for', q[0][:70]); continue
        S = sites(b)
        if not S: continue
        if '-climb' in a: climb(q[0], b, jobs); continue
        t0 = time.time(); V = [('base', [])] + [(n, [(b, apply(b, [e]))]) for n, e in S]
        pv.RES.clear() if hasattr(pv, 'RES') else None
        try: R = quick(q[0], V, jobs, quiet=True)
        except Exception as e: print('failed', q[0][:60], repr(e)[:100]); continue
        R = dict((x[0], x[1]) for x in R); base = value(R.get('base', '99999'))
        good = sorted((value(r), n, r) for n, r in R.items() if value(r) < base)
        print('%-60s %s  %d places, %d s' % (q[0][:60], R.get('base'), len(S), time.time() - t0), flush=True)
        for v, n, r in good[:8]: print('    ', r, n, flush=True)
        if '-pairs' in a:
            same = [x for x in S if value(R.get(x[0], '')) <= base + 12][:16]
            P = [(x[0] + ' | ' + y[0], [(b, apply(b, [x[1], y[1]]))]) for i, x in enumerate(same) for y in same[i + 1:] if x[1][1] <= y[1][0] or y[1][1] <= x[1][0]]
            R = quick(q[0], P, jobs, quiet=True) if P else []
            for v, n, r in sorted((value(x[1]), x[0], x[1]) for x in R if value(x[1]) < (good[0][0] if good else base))[:6]: print('    ', r, n, flush=True)


if __name__ == '__main__':
    main()
