"""Try source variants of functions in whole-program links, without changing the source files.

    from variants import *
    program('src/a.cpp', [(symbol, retail address)], [('name', [(old text, new text)]), ('other', {'src/b.cpp': [(old, new)]})])

Each variant compiles the changed files and links the program as retail was (from main, /OPT:REF, retail's object order; about
a minute and a half). The result per function is "S+Rr(ours/retail)": S instructions differ in structure, R only in registers or plain offsets,
b branches go elsewhere, then the lengths. A changed header only reaches the files of the variant, so test header changes with a full build.

    quick(symbol, [('name', [(old, new)])])

does the same for one open function in the small link that tools/context.py found for it, in seconds. It refuses functions
without one. Confirm what it finds with program() or a full build.
"""
import difflib, os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path.insert(0, 'tools')
import pv, vmx
from near2 import dis

ALL = [f for l in ('idlib', 'engine', 'game') for f in open('config/files_%s.txt' % l).read().split()]


def src(f):
    return open(f, encoding='latin1', newline='').read().replace('\r\n', '\n')


def _key(x):
    y = re.sub(r'0x8[0-9a-f]{7}', 'A', x)
    y = re.sub(r'\br(\d+)\b', lambda m: m[0] if m[1] == '1' else 'r', y); y = re.sub(r'\bv\d+\b', 'v', y); y = re.sub(r'\bf\d+\b', 'f', y)
    return re.sub(r'-?0x[0-9a-f]+|(?<![rf\w])-?\d+', '#', y)


def _regs(x):
    return re.findall(r'\b[rfv]\d+\b', x)


def code(im, a, n):
    """the instructions of a function; words of a jump table (addresses inside the function) as .case <offset>"""
    L = []
    for i in range(0, n - n % 4, 4):
        b = im.read(a + i, 4); w = int.from_bytes(b, 'big')
        L.append('.case %x' % (w - a) if a <= w < a + n and not w & 3 else vmx.dis(w) or dis(b, a + i).strip())
    return L


def _based(L):
    """per instruction: does its number depend on an address (lis), directly or through a register made from one?"""
    hi = set(); out = []
    for x in L:
        p = re.split(r'[ ,()]+', x.strip(') ')); use = set(p[1:] if p[0][:2] == 'st' or p[0][:3] == 'cmp' else p[2:])
        dep = p[0] == 'lis' or bool(use & hi); out.append(dep)
        if p[0] == 'bl' or p[0] == 'bctrl': hi = {r for r in hi if r[1:].isdigit() and int(r[1:]) > 13}
        elif len(p) > 1 and p[0][:2] != 'st' and p[0][:3] != 'cmp' and p[0][0] != 'b':
            hi.discard(p[1])
            if p[0] == 'lis' or p[0] in ('addi', 'mr', 'ori', 'add') and dep: hi.add(p[1])
    return out


def T(image, fs, sym, va, show, out):
    if sym not in fs: return 'missing'
    zero = lambda L: L[:max([i for i, x in enumerate(L) if not x.startswith('.long') or not re.match(r'\.long (0x)?0+$', x)] + [-1]) + 1]
    v = int(va, 16); A = zero(code(image, *fs[sym])); B = zero(code(pv.R, v, pv.SZ[va])); k = r = 0; sp = []; ba, bb = _based(A), _based(B)
    for op, i, j, p, q in difflib.SequenceMatcher(None, [_key(x) for x in A], [_key(x) for x in B], False).get_opcodes():
        if op == 'equal':
            d = [z for z in range(j - i) if _regs(A[i + z]) != _regs(B[p + z]) or A[i + z] != B[p + z] and not ba[i + z] and not bb[p + z] and A[i + z][0] != 'b' and '.long' not in A[i + z]]; r += len(d); sp += ['%05x' % ((v + 4 * (p + z)) & 0xfffff) for z in d]
        else:
            k += max(j - i, q - p); sp.append('%05x:%d/%d' % ((v + 4 * p) & 0xfffff, j - i, q - p))
    b = 0
    if not k:   # same structure: do the branches inside the function go to the same places?
        rel = lambda L, at: [int(m[1], 16) - at if m and at <= int(m[1], 16) < at + 4 * len(L) else None for m in (re.search(r'^b.*?(0x8[0-9a-f]{7})$', x) for x in L)]
        d = [i for i, (x, y) in enumerate(zip(rel(A, fs[sym][0]), rel(B, v))) if x != y]; b = len(d); sp += ['b%05x' % ((v + 4 * i) & 0xfffff) for i in d]
    if show: out.append('     ' + ' '.join(sp[:show]))
    return '%d+%dr%s(%d/%d)' % (k, r, '+%db' % b if b else '', len(A), len(B))


def program(files, syms, variants, jobs=4, show=0, quiet=False):
    pv.diff = T; pv.REF = True; fs = [files] if isinstance(files, str) else list(files)
    fs += [g for g in dict.fromkeys(g for _, v in variants if isinstance(v, dict) for g in v) if g.endswith('.cpp') and g not in fs]
    return pv.run(fs, ','.join(x for x in ALL if x not in fs), syms, variants, jobs=jobs, export=False, show=show, quiet=quiet)


def quick(sym, variants, jobs=8, show=0, quiet=False, near=None):
    """Variants of one open function in its small link (config/context.txt). Texts belong to the function's own file.
    near=(file, context name): a link that is only close to the whole program; compare with the 'base' of the same run."""
    import context
    if near:
        l = next(x for x in open('config/open.txt') if sym in x.split()[-1]).split(); pv.diff = T; pv.REF = False
        return pv.run([near[0]], ','.join(context.members(near[0], near[1], l[-1])), [(l[-1], l[2])], variants, jobs=jobs, export=True, show=show, quiet=quiet)
    for l in open('config/context.txt'):
        q = l.split()
        if sym in q[0]: break
    else: raise SystemExit('no small link for ' + sym)
    sym, f, name = q[0], q[1], q[3].strip()
    va = next(x.split()[2] for x in open('config/open.txt') if x.split()[-1] == sym)
    pv.diff = T; pv.REF = False
    return pv.run([f], ','.join(context.members(f, name, sym)), [(sym, va)], variants, jobs=jobs, export=context.roots(sym), show=show, quiet=quiet)


def multi(experiments, jobs=5, show=0):
    """Variants of many functions in the same whole-program links: link n holds the n-th variant of every function.

    experiments: [(symbol text, file, [('name', [(old, new)] or {file: [(old, new)]})])]; the unchanged source is link 0.
    A variant that does not compile is dropped first. Functions influence each other little, but confirm a result alone.
    """
    from concurrent.futures import ThreadPoolExecutor
    import shutil, threading
    rows = [l.split() for l in open('config/open.txt')]
    E = []
    for t, f, V in experiments:
        q = next((q for q in rows if t in q[-1]), None)
        if q is None: print('not open:', t); continue
        E.append((q[-1], q[2], f, [(n, e if isinstance(e, dict) else {f: e}) for n, e in V]))
    base = 'build/mv%d' % os.getpid(); loc = threading.local(); count = [0]; lock = threading.Lock()

    def ok(job):
        s, n, e = job
        if not hasattr(loc, 'd'):
            with lock: count[0] += 1; loc.d = base + '/w%d' % count[0]
            os.makedirs(loc.d); pv.tree(loc.d)
        d = loc.d
        try:
            for f, ss in e.items():
                raw = open(f, 'rb').read().decode('latin1'); crlf = '\r\n' in raw; t = raw.replace('\r\n', '\n')
                for a, b in ss:
                    if t.count(a) != 1: return 'SKIP %d %r' % (t.count(a), a[:50])
                    t = t.replace(a, b)
                os.remove(d + '/' + f); open(d + '/' + f, 'wb').write((t.replace('\n', '\r\n') if crlf else t).encode('latin1'))
            for f in e:
                if f.endswith('.h'): continue
                fl = [x.replace(ROOT + os.sep + 'src', os.path.abspath(d + '/src')) for x in pv.cc.FLAGS]
                fl += [] if any(g.endswith('.h') for g in e) else pv.cc.pch_flags(f, 'src/idLib' in f)
                rc, txt = pv.xdk.run('cl', fl + (['/D__IDLIB__'] if 'src/idLib' in f else []) + ['/Fo' + os.path.abspath(d + '/x.obj'), os.path.abspath(d + '/' + f)], cwd=ROOT, timeout=600)
                if rc: return 'ERR ' + ' / '.join([l for l in txt.split('\n') if 'error' in l][:2])[-220:]
            return ''
        finally:
            for f in e:
                if os.path.exists(d + '/' + f): os.remove(d + '/' + f)
                os.link(f, d + '/' + f)

    jobs_ = [(s, n, e) for s, va, f, V in E for n, e in V if e and any(e.values())]
    try:
        with ThreadPoolExecutor(8) as ex: bad = {(s, n): r for (s, n, e), r in zip(jobs_, ex.map(ok, jobs_)) if r}
    finally: shutil.rmtree(base, ignore_errors=True)
    E = [(s, va, f, [(n, e) for n, e in V if (s, n) not in bad]) for s, va, f, V in E]
    links = []
    for k in range(max(len(V) for *_, V in E)):
        d = {}
        for s, va, f, V in E:
            if k < len(V):
                for g, ss in V[k][1].items(): d.setdefault(g, []).extend(ss)
        links.append((str(k), d))
    files = list(dict.fromkeys([f for _, _, f, _ in E] + [g for _, d in links for g in d if g.endswith('.cpp')]))
    R = program(files, [(s, va) for s, va, _, _ in E], [('base', {files[0]: []})] + links, jobs=jobs, quiet=True)
    res = [r.split(' ') if r[:4] not in ('ERR ', 'SKIP', 'LINK') else [r[:60]] * len(E) for _, r in R]
    for i, (s, va, f, V) in enumerate(E):
        print('== %s  now %s' % (s[:90], res[0][i]))
        for k, (n, e) in enumerate(V): print('   %-26s %s%s' % (n, res[k + 1][i], '' if res[k + 1][i] == res[0][i] else '   *'))
        for (t, n), r in bad.items():
            if t == s: print('   %-26s %s' % (n, r))
    sys.stdout.flush()
    return {(s, n): res[k + 1][i] for i, (s, va, f, V) in enumerate(E) for k, (n, e) in enumerate(V)} | {(s, 'base'): res[0][i] for i, (s, va, f, V) in enumerate(E)}
