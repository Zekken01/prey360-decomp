"""Climb on an open function together with the inline functions it takes in: every candidate has its own copies of them.

Usage: python tools/calleeclimb.py <text in the symbol> <file:Class::Name[:n-th definition]> ...  [-k kinds] [-n candidates per link] [-j links]
                                   [-h hours] [-s seed] [-o fixed (the open function itself stays as it is)] [-m members of the link, comma separated]

The operand order and the registers of a function depend on the names inside everything that is inlined into it, so an open function
that already has its original lines can have its cause there. Each candidate rewrites (permute.py) one or two of the functions given.
Finds go to build/callee_<name>_<seed>.txt. What is found must then hold for every user of the inline function: change it in the
source and run a full build.
"""
import os, random, re, sys, threading, time
sys.path.insert(0, 'tools')
import permute as P
import climb
from miniclones import *
opt = climb.opt

class Unit(climb.Fn):
    def __init__(s, spec):
        q = spec.split(':', 1); s.file = q[0]; r = q[1]; n = 0
        m = re.match(r'(.*[A-Za-z_]):(\d+)$', r)
        if m: r, n = m[1], int(m[2])
        s.full = r; s.cls, s.name = r.rsplit('::', 1) if '::' in r else (None, r)
        t = src(s.file)
        c = [m.start() for m in re.finditer(r'(?m)^(?![ \t/*#])[^\n;{}]*\b%s(?:<\w+>)?::%s\s*\([^;{]*\{' % (s.cls, s.name) if s.cls else r'(?m)^(?![ \t/*#])[^\n;{}]*\b%s\s*\([^;{]*\{' % s.name, t)]
        i = c[n]; o = t.index('{', i); e = t.index('\n}', o) + 2; s.sig = t[i:o]; s.old = t[i:e]
        p = t.rfind('\n', 0, i - 1) + 1; s.pre = t[p:i] if t[p:i].startswith('template') else ''
        s.tree = P.Parser(P.tokens(P.resolve(t[o:e]))).block(); s.seen = set(); s.pool = [(s.tree, 'source')]
        s.yoda = len(re.findall(r'\b(\d+|[A-Z][A-Z0-9_]{3,})\s*(<|>|<=|>=|==|!=)\s*[a-z(]', P.show(s.tree, 0)))
        s.decl = None
        if s.cls:
            import glob
            for h in [s.file] + glob.glob('src/**/*.h', recursive=True):
                x = src(h)
                for c in re.finditer(r'(?m)^(?:class|struct)\s+%s\b[^;{]*\{' % s.cls, x):
                    b = x[c.end():x.find('\n};', c.end())]
                    D = [d[0] for d in re.finditer(r'(?m)^[ \t]+[^\n;(){}/#]*[\s*&]%s\s*\([^;{]*;' % s.name, b) if d[0].count(',') == s.sig.count(',')]
                    if len(D) > 1: D = [d for d in D if re.sub(r'\W+', '', d[d.index('('):]) == re.sub(r'\W+', '', s.sig[s.sig.index('('):])] or D
                    if D: s.decl = (h.replace('\\', '/'), D[0]); break
                if s.decl: break
            if not s.decl: raise SystemExit('no declaration of ' + r)

class Clones(Mini):
    def __init__(s, part, units, members=None): Mini.__init__(s, part, members); s.units = units
    def run1(s, cands, extra={}):
        texts = []; add = {}
        ren = lambda t, k: re.sub(r'\b(%s)(?=\s*\()' % '|'.join(u.name for u in s.units), lambda m: '%s_k%04d' % (m[1], k), t)
        for k, c in enumerate(cands):
            texts.append(''.join(ren(u.pre + c[u.full], k) + '\n\n' for u in s.units) + ren(c[''], k))
            for u in s.units:
                if u.decl: add.setdefault(u.decl[0], {}).setdefault(u.decl[1], []).append(re.sub(r'\b%s(?=\s*\()' % u.name, '%s_k%04d' % (u.name, k), re.sub(r'\bvirtual\s+', '', u.decl[1].split('//')[0])))
        own = s.f.decl[1] if s.f.decl else None; ex = {}
        for h, D in add.items(): ex[h] = [(d, d + '\n' + '\n'.join(x.rstrip() for x in L)) for d, L in D.items()]
        return s.link1(texts, ex)

def patch():
    """run1 of Mini with the additions to headers, without compiling the other objects again: more members change no layout"""
    import inspect, miniclones
    c = inspect.getsource(miniclones.Mini.run1).replace('def run1(', 'def link1(').replace("(s.members if extra and any(h.endswith('.h') for h in extra) else [])", '[]')
    c = c.replace('assert t.count(a)==1,(h,a,t.count(a)); t=t.replace(a,b)', 't=t.replace(a,b,1)')
    ns = dict(miniclones.__dict__); exec('class X:\n' + c, ns); Clones.link1 = ns['X'].link1
patch()

def main():
    a = []; skip = False
    for i, x in enumerate(sys.argv[1:]):
        if skip: skip = False; continue
        if x[0] == '-': skip = True; continue
        a.append(x)
    P.KINDS = tuple(x for k in opt('-k', climb.NATURAL).split(',') for x in (P.FLOW if k == 'flow' else (k,)))
    U = [Unit(x) for x in a[1:]]; mem = opt('-m', ''); M = Clones(a[0], U, mem.split(',') if mem else None)
    f = M.f; f.pool = [(f.tree, 'source')]; units = {u.full: u for u in U}
    if opt('-o', '') != 'fixed': units[''] = f
    base = {u.full: u.old for u in U}; base[''] = f.old
    B0 = dict(base); N = int(opt('-n', '40')); end = time.time() + 3600 * float(opt('-h', '0.5')); seed = int(opt('-s', '1'))
    score = lambda A: (lambda k: k[0] * 3 + k[1])(M.sr(A))
    out = 'build/callee_%s_%d.txt' % (re.sub(r'\W+', '_', a[0]).strip('_'), seed); lock = threading.Lock(); tot = [0]
    try:
        R = M.run([base, {**{n: u.body(u.tree) for n, u in units.items()}, **{'': f.old if '' not in units else f.body(f.tree)}}]); print('source', M.sr(R[0]), 'rewritten', M.sr(R[1]), flush=True)
        G = [score(R[0]), [({n: u.tree for n, u in units.items()}, [])]]
        def text(c): return {**B0, **{n: units[n].body(t) for n, t in c.items() if t is not units[n].tree}}
        def work(j):
            r = random.Random(seed * 100 + j)
            while time.time() < end and G[0]:
                C = []
                for _ in range(N):
                    with lock: c, did = r.choice(G[1])
                    c = dict(c); did = list(did)
                    for n in r.sample(sorted(units), min(len(units), r.choice((1, 1, 1, 2)))):
                        u = units[n]
                        with lock: u.pool = [(c[n], '')]; t, d = u.candidate(r)
                        c[n] = t; did.append(n.split('::')[-1] + ':' + d)
                    C.append((c, did))
                R = M.run([text(c) for c, _ in C])
                with lock:
                    tot[0] += len(C)
                    for (c, did), A in zip(C, R):
                        v = score(A)
                        if v < G[0]:
                            G[0] = v; G[1] = [(c, did)]; print(time.strftime('%H:%M:%S'), M.sr(A), tot[0], ' '.join(did)[-300:], flush=True)
                            x = text(c); open(out, 'w').write('%s %s\n' % (M.sr(A), ' '.join(did)) + '\n\n'.join(x[n] for n in x if x[n] != B0[n]) + '\n')
                        elif v == G[0]:
                            if len(G[1]) < 60: G[1].append((c, did))
                            else: G[1][r.randrange(60)] = (c, did)
        W = [threading.Thread(target=work, args=(j,)) for j in range(int(opt('-j', '4')))]
        for w in W: w.start()
        for w in W: w.join()
        print('end', G[0], tot[0], 'candidates')
    finally: M.close()

if __name__ == '__main__': main()
