"""Find, for each open function, a small link that gives exactly the code of the whole-program link.

A whole-program link takes 100 seconds, a small one 1 to 10. A small one is only good for testing if our function comes out
of it as it does in build/snap/all_ref, so that is the condition here: same instructions and registers, addresses masked,
or at least the same differences from retail.
Contexts are tried from small to large: with the files that define what the function calls (one, two and three levels deep), the
file alone, with idLib, with its directory, with both, with the neighbours too.
Results go to config/context.txt: "<symbol> <file> <seconds> <context name>"; variants.quick() uses them.

Usage: python tools/context.py [-t text in the symbol] [-j jobs] [-all (also those already in the list)] [-full (the large contexts too)]
"""
import os, re, shutil, sys, tempfile, time, threading
from concurrent.futures import ThreadPoolExecutor, as_completed
sys.path.insert(0, 'tools')
from variants import *
from variants import _key, _regs
import pe, xdk, cc
from match import link_key

OUT = 'config/context.txt'
GROUP = {'cm': ['cm'], 'ui': ['ui', 'framework'], 'venom': ['venom', 'framework'], 'framework': ['framework', 'venom'],
         'renderer': ['renderer', 'venom'], 'sound': ['sound', 'venom'], 'sys': ['sys', 'venom'],
         'Prey': ['Prey', 'game'], 'game': ['game', 'Prey']}
directory = lambda f: f.split('/')[1]
DEFS = {}       # function name -> files with a definition; filled by index()
BODY = {}       # (name, file) -> the names its bodies call


def index():
    for f in ALL + [os.path.join(r, x).replace('\\', '/') for r, _, n in os.walk('src') for x in n if x.endswith('.h')]:
        t = src(f)
        for m in re.finditer(r'(?m)^(?!#|/|\t|\}|typedef|return|else)[^\n;=]*?\b(\w+)\s*\([^;{}]*\)\s*(?:const)?\s*\{', t):
            e = t.find('\n}', m.end())
            DEFS.setdefault(m[1], set()).add(f); BODY.setdefault((m[1], f), set()).update(re.findall(r'\b(\w+)\s*\(', t[m.end():e if e > 0 else m.end()]))


def calls(f, names, depth, limit=4):
    """the files that define what the functions names (in f) call, down to a depth; names with many definitions are left out"""
    out = set(); seen = set(); level = {(n, f) for n in names}
    for _ in range(depth):
        new = set()
        for k in level:
            for c in BODY.get(k, ()):
                d = DEFS.get(c, ())
                if 0 < len(d) <= limit: new |= {(c, g) for g in d}
        level = new - seen; seen |= new; out |= {g for _, g in new}
    return sorted(x for x in out - {f} if x.endswith('.cpp'))


FULL = True      # also the large contexts, half a minute each


def contexts(f, name=None):
    if name:
        if not DEFS: index()
        last = []
        for n in (1, 2, 3):
            l = calls(f, [name], n)
            if l != last and len(l) <= 70: yield 'calls%d' % n, l
            last = l
    d = directory(f); lib = [x for x in ALL if x.startswith('src/idLib/') and x != f]
    same = [x for x in ALL if os.path.dirname(x) == os.path.dirname(f) and x != f]
    near = [x for x in ALL if directory(x) in GROUP.get(d, [d]) and x != f]
    yield 'alone', []
    if not FULL: return
    if d != 'idLib': yield 'idlib', lib
    yield 'dir', same
    if d != 'idLib': yield 'dir+idlib', same + lib; yield 'near+idlib', near + lib


HELPER = 'src/game/physics/Physics_Player.cpp'    # with it in the link, float constants share a base register as in the whole program; found by trying every file


def members(f, name, sym):
    for n, l in contexts(f, fname(sym)):
        if n == name: return l + [HELPER] * (HELPER != f and HELPER not in l)


def fname(sym):
    return re.match(r'\?*4?(\w+)@', sym)[1]


def link(d, objs, sym):
    """(image, functions) of a link in directory d; objs: [(object used for the order, object)]"""
    objs = sorted(objs, key=lambda x: link_key(x[0])); rsp = os.path.join(d, 't.rsp')
    open(rsp, 'w').write('\n'.join('"%s"' % o for _, o in objs))
    for e in ('pe', 'exe', 'map'):
        if os.path.exists(d + '/t.' + e): os.remove(d + '/t.' + e)
    args = ['/nologo', '/LTCG', '/NODEFAULTLIB', '/FORCE:UNRESOLVED', '/OPT:NOICF', '/IGNORE:4006,4088,4102,4197',
            '/NOENTRY', '/DLL', '/OPT:REF', '/EXPORT:' + sym, '/OUT:t.exe', '/MAP:t.map', '@' + rsp]
    _, txt = xdk.run('link', args, cwd=d, timeout=60)
    if not os.path.exists(d + '/t.pe'): return None, txt
    try: I = pe.Image(d + '/t.pe')
    except ValueError: return None, 'empty image'
    return I, {s: (a, z) for a, z, s in pv.map_functions(open(d + '/t.map', encoding='latin1').read(), I)}


def lines(I, a, n):
    L = code(I, a, n)
    while L and re.match(r'\.long (0x)?0+$', L[-1]): L.pop()
    return [(_key(x), _regs(x)) for x in L]


def against(L, want):
    """the places in retail where L differs from it"""
    import difflib
    out = []
    for op, i, j, p, q in difflib.SequenceMatcher(None, [x[0] for x in L], [x[0] for x in want], False).get_opcodes():
        if op == 'equal': out += [('r', p + z, tuple(L[i + z][1])) for z in range(j - i) if L[i + z][1] != want[p + z][1]]
        else: out.append((op, p, q, tuple(x[0] for x in L[i:j])))
    return out


def main():
    av = sys.argv[1:]; opt = lambda k, d: av[av.index(k) + 1] if k in av else d
    global FULL
    text = opt('-t', ''); jobs = int(opt('-j', '8')); FULL = '-full' in av
    W = pe.Image('build/snap/all_ref.pe'); whole = {s: (a, z) for a, z, s in pv.map_functions(open('build/snap/all_ref.map', encoding='latin1').read(), W)}
    have = {}
    if os.path.exists(OUT): have = {l.split(None, 1)[0]: l for l in open(OUT)}
    obj = {}
    for f in ALL: obj.setdefault(os.path.basename(f)[:-4].lower(), []).append(f)
    todo = []; retail = {}
    for l in open('config/open.txt'):
        q = l.split(); s = q[-1]
        if text not in s or s not in whole or (s in have and '-all' not in av): continue
        c = obj.get(q[4][:-4].lower(), []) if q[4].endswith('.obj') else []
        todo.append((s, c)); retail[s] = lines(pv.R, int(q[2], 16), 4 * int(q[3].split('/')[1]))
    # rows without an object: ask the map
    owner = {}
    for l in open('build/snap/all_ref.map', errors='replace'):
        q = l.split()
        if len(q) > 3 and q[-1].endswith('.obj'): owner[q[1]] = q[-1].split(':')[-1]
    index()
    loc = threading.local(); lock = threading.Lock(); base = os.path.abspath('build/ctx%d' % os.getpid())

    def one(t):
        s, c = t
        if len(c) != 1: c = obj.get(owner.get(s, '')[:-4].lower(), c)
        if len(c) != 1: c = sorted(x for x in DEFS.get(fname(s), ()) if not c or x in c)[:2]
        if not hasattr(loc, 'd'):
            with lock: os.makedirs(base, exist_ok=True); loc.d = tempfile.mkdtemp(dir=base)
        want = lines(W, *whole[s]); best = None
        for f in c:
            for name, l in contexts(f, fname(s)):
                t0 = time.time(); I, fs = link(loc.d, [(cc.obj_path(x),) * 2 for x in [f] + l + [HELPER] * (HELPER != f and HELPER not in l)], s); dt = time.time() - t0
                if I is None or s not in fs: continue
                got = lines(I, *fs[s])
                if got == want or against(got, retail[s]) == against(want, retail[s]): return s, f, dt, name
                k = sum(1 for a, b in zip(got, want) if a != b) + abs(len(got) - len(want))
                if best is None or k < best[0]: best = (k, name)
        return s, c[0] if c else '-', -1, 'none best=%s' % (best,)
    try:
        with ThreadPoolExecutor(jobs) as ex:
            for r in as_completed([ex.submit(one, t) for t in todo]):
                try: s, f, dt, name = r.result()
                except Exception as e: print('failed:', repr(e)[:150], flush=True); continue
                print('%-60s %-34s %5.1f %s' % (s[:60], f, dt, name), flush=True)
                if dt >= 0:
                    have[s] = '%s %s %.1f %s\n' % (s, f, dt, name)
                    open(OUT, 'w', newline='\n').writelines(have[k] for k in sorted(have))
    finally:
        shutil.rmtree(base, ignore_errors=True)
        open(OUT, 'w', newline='\n').writelines(have[k] for k in sorted(have))


if __name__ == '__main__':
    main()
