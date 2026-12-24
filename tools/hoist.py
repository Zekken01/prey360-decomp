"""Try where the locals of a function are declared: once at its top, or in every block that uses them.

A variable declared in three blocks is three variables to the code generator, and the number of variables decides the order
of commutative operands and some registers. idDict::Set and idDict::operator= became equal when idStrPool::AllocString got one
'entry' at its top instead of one in each of its two loops.

For the functions of config/open.txt (or the symbols that contain a given text) this makes versions of the source with
  hoist <name>     all block declarations of a name (same type) replaced by one at the top
  split <name>     a counter declared at the top replaced by one in every for statement
  all              every hoist that is possible
compiles the file, links it (small link if there is one, see context.py, else the whole program) and prints the versions that come closer to retail.

Usage: python tools/hoist.py [-t text in the symbol] [-m most structural differences] [-j jobs] [-small (only functions with a small link)] [-whole]
"""
import os, re, subprocess, sys
sys.path.insert(0, 'tools')
from variants import *

TYPE = r'(?:const |unsigned |static_cast)?[A-Za-z_][\w:]*(?:<[^;=<>]*>)?'
DECL = re.compile(r'^(\t{2,})((?:const |unsigned )*[A-Za-z_][\w:]*(?:<[^;=()]*>)?)[ \t]+(\**)(\w+)( = [^;]*)?;', re.M)
FOR = re.compile(r'\bfor \( (int|unsigned int) (\w+) = ')
SKIP = {'return', 'delete', 'goto', 'else', 'case', 'break', 'continue', 'typedef', 'static', 'extern'}


def find(sym):
    """(file, body) of the definition of a symbol"""
    m = re.match(r'\?(\w+)@(\w+)@@', sym)
    if m: pat = r'\b%s::%s\(' % (m[2], m[1])
    else:
        m = re.match(r'\?(\w+)@@Y', sym)
        if not m: return None
        pat = r'\b%s\(' % m[1]
    for f in FILES:
        t = src(f)
        for d in re.finditer(r'(?m)^[A-Za-z][^\n;]*' + pat + r'[^;{]*\{\n', t):
            e = t.find('\n}\n', d.end())
            if e < 0: continue
            yield f, t[d.start():e + 3], d.end() - d.start()


def versions(body, h):
    out = []; allv = body; names = {}
    for m in DECL.finditer(body, h):
        if m[2] in SKIP or m[2].split()[-1] in SKIP: continue
        names.setdefault((m[2], m[3], m[4]), []).append('b')
    for m in FOR.finditer(body, h): names.setdefault((m[1], '', m[2]), []).append('f')
    byname = {}
    for k in names: byname.setdefault(k[2], []).append(k)
    top = ''
    for (t, p, n), l in names.items():
        if len(l) < 2 or len(byname[n]) > 1: continue
        if re.search(r'(?m)^\t[\w:]+[ \t]+\**%s\b[^(;]*;' % n, body[h:]): continue

        def one(b):
            b = re.sub(r'(?m)^(\t{2,})%s[ \t]+%s%s( = [^;]*;)' % (re.escape(t), re.escape(p), n), r'\1%s\2' % n, b)
            b = re.sub(r'(?m)^\t{2,}%s[ \t]+%s%s;\n' % (re.escape(t), re.escape(p), n), '', b)
            return re.sub(r'\bfor \( %s %s = ' % (re.escape(t), n), 'for ( %s = ' % n, b)
        d = '\t%s %s%s;\n' % (t, p, n)
        if 'struct' in t: continue
        out.append(('hoist ' + n, body[:h] + d + one(body[h:]))); allv = allv[:h] + one(allv[h:]); top += d
    if len(out) > 1: out.append(('all', allv[:h] + top + allv[h:]))
    for m in re.finditer(r'(?m)^\t(int)[ \t]+((?:\w+, *)*\w+);\n', body[h:]):
        for n in re.split(r', *', m[2]):
            uses = len(re.findall(r'\bfor \( %s = ' % n, body))
            if uses < 1: continue
            rest = [x for x in re.split(r', *', m[2]) if x != n]
            b = body[h:].replace(m[0], '\tint %s;\n' % ', '.join(rest) if rest else '', 1)
            out.append(('split ' + n, body[:h] + re.sub(r'\bfor \( %s = ' % n, 'for ( int %s = ' % n, b)))
    return out


FILES = []


def main():
    av = sys.argv[1:]
    opt = lambda k, d: av[av.index(k) + 1] if k in av else d
    text = opt('-t', ''); most = int(opt('-m', '8')); jobs = int(opt('-j', '5'))
    for g in ('idlib', 'game', 'engine'):
        FILES.extend(l.strip().replace('\\', '/') for l in open('config/files_%s.txt' % g) if l.strip() and 'xdksamples' not in l)
    small = {l.split()[0] for l in open('config/context.txt')} if os.path.exists('config/context.txt') else set(); byfile = {}
    for l in open('config/open.txt'):
        q = l.split()
        if text not in q[-1] or int(q[0]) > most: continue
        for f, body, h in find(q[-1]):
            v = versions(body, h)
            if v and q[-1] in small and '-whole' not in av:
                print('==', q[-1][:70], flush=True)
                quick(q[-1], [('base', [])] + [(n, [(body, x)]) for n, x in v], jobs=jobs)
            elif v and '-small' not in av: byfile.setdefault(f, []).append((q[-1], q[2], body, v))
            break
    for f, l in byfile.items():
        # versions of different functions of a file share a link
        rows = max(len(x[3]) for x in l)
        V = [('base', [])] + [(str(k), [(b, v[k][1]) for _, _, b, v in l if k < len(v)]) for k in range(rows)]
        print('==', f, flush=True)
        for s, va, b, v in l: print('  ', s[:60], [n for n, _ in v], flush=True)
        program(f, [(s, va) for s, va, _, _ in l], V, jobs=jobs)


if __name__ == '__main__':
    main()
