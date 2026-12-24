"""Find, for each open function, a small link that gives exactly the code of the whole-program link.

A whole-program link takes 100 seconds, a small one 1 to 10. A small one is only good for testing if our function comes out
of it as it does in build/snap/all_ref, so that is the condition here: same instructions and registers, addresses masked,
or at least the same differences from retail.
Contexts are tried from small to large: the file alone, then with the files of the functions it calls in our full link, one level, two and all;
then the same with its callers as roots, and with the files its source names. -full also follows everything the linker reports as missing. With -names, the older way: with the files that define what the function calls (one, two and three levels deep), the
file alone, with idLib, with its directory, with both, with the neighbours too.
Results go to config/context.txt: "<symbol> <file> <seconds> <context name>"; variants.quick() uses them.

Usage: python tools/context.py [-t text in the symbol] [-j jobs] [-all (also those already in the list)] [-names [-full (the large contexts too)]]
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


CALL = {}
OWNER = {}      # symbol -> files whose object defines it, from the full link


def owners():
    byobj = {}
    for f in ALL: byobj.setdefault(os.path.basename(f)[:-4].lower(), []).append(f)
    for l in open('build/snap/all.map', errors='replace'):
        q = l.split()
        if len(q) > 3 and q[-1].endswith('.obj') and ':' in q[0]:
            for f in byobj.get(q[-1].split(':')[-1][:-4].lower(), ()): OWNER.setdefault(q[1], set()).add(f)


TREE = {}       # function -> functions it calls, in our full link


def calltree(W, whole):
    at = {a: n for n, (a, z) in whole.items()}
    for n, (a, z) in whole.items():
        try: d = W.read(a, z)
        except Exception: continue
        c = set()
        for i in range(0, len(d) - 3, 4):
            if d[i] >> 2 != 18: continue
            w = int.from_bytes(d[i:i + 4], 'big'); o = w & 0x3fffffc; o -= 0x4000000 if o & 0x2000000 else 0
            m = at.get(a + i + o)
            if m and m != n: c.add(m)
        TREE[n] = c


def callers(wanted, most=6):
    """{symbol: functions that call it in our full link}, for those with few callers"""
    out = {s: set() for s in wanted}
    for n, c in TREE.items():
        for m in c & out.keys(): out[m].add(n)
    return {s: sorted(c) for s, c in out.items() if 0 < len(c) <= most and all(x in OWNER for x in c)}


def tree(f, sym, start=(), most=70):
    """(name, files): the files of the functions called from sym, one level, two levels, all"""
    have = {f, HELPER} | set(start); seen = {sym}; level = {sym}; last = None
    for k in range(1, 40):
        level = {c for n in level for c in TREE.get(n, ())} - seen; seen |= level
        have |= {x for c in level for x in OWNER.get(c, ())}
        now = sorted(have - {f, HELPER})
        if len(now) > most: return
        if (k <= 2 or not level) and now != last: last = now; yield 'link%s' % (k if level else 'all'), now
        if not level: return


def needed(d, files, sym):
    """the files that define what a link of these files reports as missing"""
    objs = sorted((pv.snap(cc.obj_path(x)) for x in files), key=link_key); open(d + '/n.rsp', 'w').write('\n'.join('"%s"' % o for o in objs))
    _, t = xdk.run('link', ['/nologo', '/LTCG', '/NODEFAULTLIB', '/FORCE:UNRESOLVED', '/OPT:NOICF', '/NOENTRY', '/DLL', '/OPT:REF'] + ['/EXPORT:' + x for x in ([sym] if isinstance(sym, str) else sym)] + ['/OUT:n.exe', '@n.rsp'], cwd=d, timeout=60)
    out = set()
    for m in re.finditer(r'unresolved external symbol .*?\((\?[^\s()]*(?:\([^()]*\))?[^\s()]*)\)', t): out |= OWNER.get(m[1], set())
    return out


def closures(d, f, sym, levels=5, most=90, start=()):
    have = list(dict.fromkeys([f, HELPER] + list(start)))
    if start: yield 'link0', [x for x in have if x not in (f, HELPER)]
    for k in range(1, levels + 1):
        new = needed(d, have, sym) - set(have)
        if not new or len(have) + len(new) > most: return
        have += sorted(new); yield 'link%d' % k, [x for x in have if x not in (f, HELPER)]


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


def roots(sym):
    """what the small link of a function exports: itself, or its callers when they decide its form"""
    for l in open(OUT):
        q = l.split()
        if q[0] == sym and len(q) > 5 and q[5] != '-': return q[5:]
    return [sym]


def members(f, name, sym):
    if name.startswith('link'):
        for l in open(OUT):
            q = l.split()
            if q[0] == sym and len(q) > 4: return [x for x in q[4].split(';') if x != '-'] + [HELPER] * (HELPER != f)
        return None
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
            '/NOENTRY', '/DLL', '/OPT:REF'] + ['/EXPORT:' + x for x in ([sym] if isinstance(sym, str) else sym)] + ['/OUT:t.exe', '/MAP:t.map', '@' + rsp]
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
    global CALL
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
    index(); owners(); calltree(W, whole); CALL = callers([t[0] for t in todo])
    loc = threading.local(); lock = threading.Lock(); base = os.path.abspath('build/ctx%d' % os.getpid())

    def one(t):
        s, c = t
        if len(c) != 1: c = obj.get(owner.get(s, '')[:-4].lower(), c)
        if len(c) != 1: c = sorted(x for x in DEFS.get(fname(s), ()) if not c or x in c)[:2]
        if not hasattr(loc, 'd'):
            with lock: os.makedirs(base, exist_ok=True); loc.d = tempfile.mkdtemp(dir=base)
        want = lines(W, *whole[s]); best = None
        for f in c:
            up = CALL.get(s, ()); tries = [('alone', [], s)]
            if '-names' in av: tries = [(n, l, s) for n, l in contexts(f, fname(s))]

            def every():
                yield from tries
                if '-names' in av: return
                named = sorted({x for n, l in contexts(f, fname(s)) if n == 'calls1' for x in l})
                for n, l in tree(f, s): yield n, l, s
                if up:
                    own = sorted({x for u in up for x in OWNER[u]} - {f, HELPER}); yield 'link0', own, up
                    for n, l in tree(f, s, own): yield n, l, up
                if named:
                    for n, l in tree(f, s, named): yield n, l, s
                if '-full' in av:
                    for n, l in closures(loc.d, f, s, 3, 60): yield n, l, s
            for name, l, root in every():
                t0 = time.time(); I, fs = link(loc.d, [(cc.obj_path(x),) * 2 for x in [f] + l + [HELPER] * (HELPER != f and HELPER not in l)], root); dt = time.time() - t0
                if I is None or s not in fs: continue
                got = lines(I, *fs[s])
                if got == want or against(got, retail[s]) == against(want, retail[s]):
                    return s, f, dt, name + (' %s %s' % (';'.join(l) or '-', '-' if root == s else ' '.join(root)) if name.startswith('link') else '')
                k = sum(1 for x, y in zip(got, want) if x != y) + abs(len(got) - len(want))
                if best is None or k < best[0]: best = (k, name)
        return s, c[0] if c else '-', -1, 'none best=%s' % (best,)
    try:
        with ThreadPoolExecutor(jobs) as ex:
            for r in as_completed([ex.submit(one, t) for t in todo]):
                try: s, f, dt, name = r.result()
                except Exception as e: print('failed:', repr(e)[:150], flush=True); continue
                print('%-60s %-34s %5.1f %s' % (s[:60], f, dt, name[:60]), flush=True)
                if dt >= 0:
                    have[s] = '%s %s %.1f %s\n' % (s, f, dt, name)
                    open(OUT, 'w', newline='\n').writelines(have[k] for k in sorted(have))
    finally:
        shutil.rmtree(base, ignore_errors=True)
        open(OUT, 'w', newline='\n').writelines(have[k] for k in sorted(have))


if __name__ == '__main__':
    main()
