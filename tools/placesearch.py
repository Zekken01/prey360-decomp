"""Finds the place of misplaced functions by real links: one link tests one new arrangement for every file at once.

Usage: python tools/placesearch.py [-j links at once] [-n most arrangements per file] [-f part of the file name] [-o results file]

tools/moves.py says which functions stand elsewhere in the code section. For each of them the arrangements are: the function at every
other place of its file, and each function of the file that it calls (or that calls it) directly behind and before it. An arrangement
is scored by how many functions of its object, among those of all objects not under test, stand out of retail's order; one that loses a function (moved into code that is
compiled out) does not count. A result still has to agree with the order of the strings (tools/mentions.py, tools/rdiff.py).
"""
import bisect, collections, glob, os, pickle, re, shutil, subprocess, sys, threading, time
sys.path.insert(0, 'tools')
import pv, cc, xdk, pe
from variants import ALL, src
from match import link_key, library_args
from order06 import chunks, conditional
opt = lambda k, d: sys.argv[sys.argv.index(k) + 1] if k in sys.argv else d
RET = {}
for l in open('config/coverage_all.txt'):
    q = l.split(None, 3)
    if len(q) == 4 and q[2] != 'LIB':
        for s in q[3].split(): RET.setdefault(s.split(':')[-1], int(q[0], 16))
BASE = {os.path.splitext(os.path.basename(f))[0].lower() + '.obj': f for f in ALL}

def functions(mapfile):
    M = collections.defaultdict(dict)
    for l in open(mapfile, encoding='latin1'):
        m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+f\s+(?:i\s+)?(\S+)\s*$', l)
        if m: M[re.sub(r'^src_(\w+_)?', '', m[3].lower()) if m[3].lower() not in BASE else m[3].lower()].setdefault(m[1], int(m[2], 16))
    return M

def longest(v):
    t = []
    for x in v:
        i = bisect.bisect_left(t, x); t[i:i + 1] = [x]
    return len(t)

ANCHOR = []     # functions of the objects that are not under test
def score(M, obj, names):
    """how many functions of the object (and the others around them) stand out of retail's order"""
    f = M.get(obj, {}); lost = [n for n in names if n not in f]
    if lost: return None
    A = M.get('anchors')
    if not A: A = M['anchors'] = [(M[a][n], RET[n]) for a, n in ANCHOR if n in M.get(a, ())]; M['least'] = longest([v for _, v in sorted(A)])
    return len(names) + M['least'] - longest([v for _, v in sorted([(f[n], RET[n]) for n in names] + A)])

def move(t, name, target, where):
    C = {c[0]: c for c in chunks(t)}; L = t.split('\n')
    if name not in C or target not in C or name == target: return None
    _, s, e = C[name]; _, ts, te = C[target]
    if conditional(L, s, e): return None
    body = L[s:e]; at = te if where == 'behind' else ts
    if at in (s, e): return None
    b = 0
    while s - 1 - b >= 0 and L[s - 1 - b] == '' and b < 3: b += 1
    n = max(b, 1); piece = [''] * n + body if where == 'behind' else body + [''] * n
    if at >= e: L[at:at] = piece; del L[s - b:e]
    elif at <= s - b: del L[s - b:e]; L[at:at] = piece
    else: return None
    return '\n'.join(L)

def plain(sym):
    m = re.match(r'\?([^@?]+)@(?:([^@?]+)@)?@', sym)
    if m: return (m[2] + '::' if m[2] else '') + m[1]
    m = re.match(r'\?\?([01])(\w+)@@', sym)
    return m and m[2] + '::' + ('~' if m[1] == '1' else '') + m[2]

def main():
    M0 = functions('build/snap/all_ref.map'); G = pickle.load(open('build/cg/graph.pickle', 'rb')); calls = G[0]
    mv = subprocess.run([sys.executable, 'tools/moves.py'], capture_output=True, text=True).stdout.split('\n'); F = collections.defaultdict(list)
    for l in mv[1:]:
        q = l.split()
        if len(q) == 5 and re.match(r'\w+\.obj$', q[0]) and q[0].lower() in BASE: F[q[0].lower()].append(q[4])
    W = {}; ANCHOR.extend((o, n) for o, v in M0.items() if o in BASE and o not in F for n in v if n in RET)
    for obj, S in F.items():
        f = BASE[obj]
        if opt('-f', '') not in f: continue
        names = [n for n in M0[obj] if n in RET]; t = src(f); C = [c[0] for c in chunks(t)]; at = {}
        for c in C: at.setdefault(c.split('#')[0], c)
        A = []; inside = set(M0[obj])
        for s in S:
            n = at.get(plain(s) or '')
            if not n: print('   no definition found', f, s[:70]); continue
            near = [at.get(plain(c.split(':')[-1]) or '') for c in calls.get(s, ()) if c.split(':')[-1] in inside] + [at.get(plain(c.split(':')[-1]) or '') for c, v in calls.items() if s in v and c.split(':')[-1] in inside]
            for c in dict.fromkeys(x for x in near if x and x != n): A += [(c, n, 'behind'), (c, n, 'before')]
            A += [(n, c, 'behind') for c in C if c != n] + [(n, C[0], 'before')]
        seen = {t}; V = []
        for a in dict.fromkeys(A):
            u = move(t, *a)
            if u and u not in seen: seen.add(u); V.append((a, u))
        base = score(M0, obj, names); m = int(opt('-n', '60')); W[f] = (obj, names, base, V[:m]); print('%-44s %3d out of order, %d arrangements' % (f, base, len(V)), flush=True)
    todo = list(range(max(len(v[3]) for v in W.values()))); R = collections.defaultdict(list); lock = threading.Lock(); root = 'build/ps%d' % os.getpid()
    out = open(opt('-o', 'build/placesearch.txt'), 'w')
    def work(k):
        d = '%s/w%d' % (root, k); os.makedirs(d); pv.tree(d)
        while True:
            with lock:
                if not todo: return
                i = todo.pop(0)
            T = {f: v[3][i] for f, v in W.items() if i < len(v[3])}; objs = {}
            for f, (a, u) in T.items():
                crlf = b'\r\n' in open(f, 'rb').read(); os.remove(d + '/' + f); open(d + '/' + f, 'wb').write((u.replace('\n', '\r\n') if crlf else u).encode('latin1'))
                o = os.path.abspath(d + '/' + os.path.basename(cc.obj_path(f))); fl = [x.replace(cc.xdk.ROOT + os.sep + 'src', os.path.abspath(d + '/src')) for x in cc.FLAGS] + cc.pch_flags(f, 'src/idLib' in f)
                rc, tx = xdk.run('cl', fl + (['/D__IDLIB__'] if 'src/idLib' in f else []) + ['/Fo' + o, os.path.abspath(d + '/' + f)], cwd=cc.xdk.ROOT, timeout=600)
                if not rc: objs[f] = o
            P = sorted(((cc.obj_path(f), objs.get(f) or pv.snap(cc.obj_path(f))) for f in ALL), key=lambda x: link_key(x[0]))
            open(d + '/t.rsp', 'w').write('\n'.join('"%s"' % o for _, o in P))
            for e in ('pe', 'map'):
                if os.path.exists(d + '/t.' + e): os.remove(d + '/t.' + e)
            _, tx = xdk.run('link', ['/nologo', '/LTCG', '/NODEFAULTLIB', '/FORCE:UNRESOLVED', '/IGNORE:4006,4088,4102,4197', '/OPT:REF', '/OPT:ICF'] + library_args()
                            + ['/OUT:t.exe', '/MAP:t.map', '@t.rsp'], cwd=os.path.abspath(d), timeout=3000)
            M = functions(d + '/t.map') if os.path.exists(d + '/t.pe') else {}
            for f in T: os.remove(d + '/' + f); os.link(f, d + '/' + f)
            with lock:
                for f in objs:
                    obj, names, base, _ = W[f]; s = score(M, obj, names); R[f].append((s, T[f][0]))
                    if s is not None and s < base: print('%s %-40s %d -> %d  %s %s %s' % (time.strftime('%H:%M'), f, base, s, *(T[f][0][x] for x in (0, 2, 1))), file=out, flush=True)
                print('%s link %d done' % (time.strftime('%H:%M'), i), flush=True)
    try:
        H = [threading.Thread(target=work, args=(k,)) for k in range(int(opt('-j', '4')))]
        for h in H: h.start()
        for h in H: h.join()
        for f, L in R.items():
            b = W[f][2]; G2 = sorted(x for x in L if x[0] is not None and x[0] < b)
            print('== %s: %d now, %d tested' % (f, b, len(L)), file=out)
            for s, a in G2[:8]: print('   %d  %s %s %s' % (s, a[0], a[2], a[1]), file=out)
    finally: shutil.rmtree(root, ignore_errors=True)

if __name__ == '__main__': main()
