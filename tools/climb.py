"""Search all open functions at once in whole-program links: every link holds one new candidate of each function.

Usage: python tools/climb.py [-t text in the symbol] [-k kinds] [-j links at once] [-h hours] [-s seed]

Each function climbs on its own: a candidate is one to four random rewrites (permute.py) of one of its best versions so far, and
equal scores are kept, so it can drift. A link of two to three minutes thus tests some 40 candidates. A file that does not
compile is replaced by its present source for that link. The best version of each function goes to build/climb/<function>.txt
as soon as it is found, with its score; a later run starts from there while the source is unchanged. Nothing in src is changed. Read what it finds
before using it: only forms that a programmer would write belong into the source.
"""
import glob, hashlib, os, random, re, shutil, sys, threading, time
sys.path.insert(0, 'tools')
import permute as P
import flowmulti as F
from variants import *
from match import link_key, library_args
opt = F.opt
NATURAL = 'split,join,hoist,sink,inline,type,declmove,call,comp,swap,chain,unchain,expr,paren,' + ','.join(P.FLOW)
OUT = opt('-o', 'build/climb')
P.MIRROR.clear()  # i < n stays i < n: n > i often helps the operand order, but is not how anybody writes a loop

def value(t):
    m = re.match(r'(\d+)\+(\d+)r(?:\+(\d+)b)?', t)
    return int(m[1]) * 4 + int(m[2]) + int(m[3] or 0) if m else 1 << 20

class Fn:
    def __init__(s, l):
        s.sym, s.va, obj = l.split()[-1], l.split()[2], l.split()[4]; s.file = None
        for f in (F.files().get(obj.rsplit('.', 1)[0].lower(), []) if obj != '?' else ALL):
            t = src(f); i = F.start(t, s.sym)
            if i is not None: s.file = f; break
        else: return
        o = t.index('{', i); e = t.index('\n}', o) + 2; s.old = t[i:e]; s.sig = t[i:o]
        if t.count(s.old) != 1: s.file = None; return
        try: s.tree = P.Parser(P.tokens(P.resolve(t[o:e]))).block()
        except (ValueError, IndexError): s.file = None; return
        s.name = re.sub(r'\W+', '_', s.sym)[1:60]; s.key = hashlib.md5(s.old.encode()).hexdigest()[:10]
        s.pool, s.best, s.seen, s.tries = [], None, set(), 0
        s.yoda = len(re.findall(r'\b(\d+|[A-Z][A-Z0-9_]{3,})\s*(<|>|<=|>=|==|!=)\s*[a-z(]', P.show(s.tree, 0)))
        p = '%s/%s.txt' % (OUT, s.name)
        s.kept = open(p).read().split('\n', 1) if os.path.exists(p) else None
        if s.kept and s.key not in s.kept[0]: s.kept = None
    def body(s, tree): return s.sig + P.show(tree, 0).rstrip('\n')
    def candidate(s, r):
        for _ in range(60):
            t = P.copy(r.choice(s.pool)[0]); did = []
            for _ in range(r.choice((1, 1, 2, 2, 3, 4))):
                k = P.mutate(t, r)
                if k: did.append(k)
            b = re.sub(r'result\d{4}', 'result1', P.show(t, 0)); h = hash(b)
            if re.search(r'\b(\d+|[A-Z][A-Z0-9_]{3,})\s*(<|>|<=|>=|==|!=)\s*[a-z(]', b) and len(re.findall(r'\b(\d+|[A-Z][A-Z0-9_]{3,})\s*(<|>|<=|>=|==|!=)\s*[a-z(]', b)) > s.yoda: continue  # 0 > count
            if b.count('(*(') > P.show(s.tree, 0).count('(*('): continue  # a[i] as *( a + i ) is not how anybody writes it
            if did and h not in s.seen: s.seen.add(h); return t, '+'.join(did)
        return s.pool[0][0], 'same'
    def result(s, tree, did, txt):
        v = value(txt); s.tries += 1
        if s.best is None or v < s.best:
            if s.best is not None:
                print('%s %-60s %s -> %s  %s' % (time.strftime('%H:%M'), s.sym[:60], s.txt, txt, did), flush=True)
                open('%s/%s.txt' % (OUT, s.name), 'w').write('%s %s %s\n%s\n' % (s.key, txt, s.sym, s.body(tree)))
            s.best, s.txt, s.pool = v, txt, [(tree, did)]
        elif v == s.best:
            if len(s.pool) < 40: s.pool.append((tree, did))
            else: s.pool[random.randrange(1, 40)] = (tree, did)

def main():
    P.KINDS = tuple(x for k in opt('-k', NATURAL).split(',') for x in (P.FLOW if k == 'flow' else (k,)))
    os.makedirs(OUT, exist_ok=True); jobs = int(opt('-j', '5')); end = time.time() + 3600 * float(opt('-h', '3'))
    fns = [f for f in (Fn(l) for l in open('config/open.txt') if re.search(opt('-t', ''), l.split()[-1])) if f.file]
    files = sorted({f.file for f in fns}); print(len(fns), 'functions in', len(files), 'files', flush=True)
    base = 'build/climb%d' % os.getpid(); lock = threading.Lock(); rnd = random.Random(int(opt('-s', '1'))); links = [0]
    pairs0 = [(pv.cc.obj_path(c), pv.snap(pv.cc.obj_path(c))) for c in ALL]
    def compile_(d, f, text, obj):
        raw = open(f, 'rb').read().decode('latin1'); crlf = '\r\n' in raw
        p = d + '/' + f; os.remove(p); open(p, 'wb').write((text.replace('\n', '\r\n') if crlf else text).encode('latin1'))
        fl = [x.replace(ROOT + os.sep + 'src', os.path.abspath(d + '/src')) for x in pv.cc.FLAGS] + pv.cc.pch_flags(f, 'src/idLib' in f)
        rc, _ = pv.xdk.run('cl', fl + (['/D__IDLIB__'] if 'src/idLib' in f else []) + ['/Fo' + obj, os.path.abspath(p)], cwd=ROOT, timeout=900)
        return not rc
    TEXT = {f: src(f) for f in files}
    def link(d, cand):
        """cand: {function: tree}; returns {function: score text} of those that compiled"""
        mine, good = {}, {}
        for f in files:
            fs = [x for x in cand if x.file == f]
            if not fs: continue
            for part in ([fs] if len(fs) == 1 else [fs, fs[:len(fs) // 2], fs[len(fs) // 2:]]):  # one bad candidate should not cost all
                t = TEXT[f]
                for x in part: t = t.replace(x.old, x.body(cand[x]))
                o = os.path.abspath(d + '/' + f.replace('/', '_') + '.obj')
                if compile_(d, f, t, o): mine[pv.cc.obj_path(f)] = o; good.update((x, 1) for x in part); break
        pairs = sorted(((a, mine.get(a, b)) for a, b in pairs0), key=lambda x: link_key(x[0]))
        pairs += [(p, p) for p in EXTRA]; pairs.sort(key=lambda x: link_key(x[0]))
        open(d + '/t.rsp', 'w').write('\n'.join('"%s"' % o for _, o in pairs))
        for e in ('pe', 'exe', 'map'):
            if os.path.exists(d + '/t.' + e): os.remove(d + '/t.' + e)
        pv.xdk.run('link', ['/nologo', '/LTCG', '/NODEFAULTLIB', '/FORCE:UNRESOLVED', '/IGNORE:4006,4088,4102,4197', '/OPT:REF', '/OPT:ICF'] + library_args()
                   + ['/OUT:t.exe', '/MAP:t.map', '@t.rsp'], cwd=os.path.abspath(d), timeout=3000)
        if not os.path.exists(d + '/t.pe'): return {}
        I = pv.pe.Image(d + '/t.pe'); fs = {s: (a, z) for a, z, s in pv.map_functions(open(d + '/t.map', encoding='latin1').read(), I)}
        return {x: T(I, fs, x.sym, x.va, 0, []) for x in good}
    known = {os.path.abspath(a).lower() for a, _ in pairs0}
    EXTRA = [p for p in glob.glob('build/obj/**/*.obj', recursive=True) if os.path.abspath(p).lower() not in known]
    EXTRA = [os.path.abspath(p) for p in EXTRA]
    def worker(n):
        d = '%s/w%d' % (base, n); os.makedirs(d); pv.tree(d)
        for g in glob.glob('build/xdksamples/*'):
            os.makedirs(d + '/build/xdksamples', exist_ok=True); os.link(g, d + '/' + g.replace('\\', '/'))
        while time.time() < end:
            with lock:
                live = [f for f in fns if f.best]
                if not live: return
                c = {f: f.candidate(rnd) for f in live}
            r = link(d, {f: t for f, (t, _) in c.items()})
            with lock:
                links[0] += 1
                for f, t in r.items(): f.result(c[f][0], c[f][1], t)
                if links[0] % 20 == 0: print('%s link %d, tries per function %d to %d' % (time.strftime('%H:%M'), links[0], min(f.tries for f in fns), max(f.tries for f in fns)), flush=True)
    try:
        d = base + '/w0'; os.makedirs(d); pv.tree(d)
        for g in glob.glob('build/xdksamples/*'):
            os.makedirs(d + '/build/xdksamples', exist_ok=True); os.link(g, d + '/' + g.replace('\\', '/'))
        plain = link(d, {}); I = pv.pe.Image(d + '/t.pe'); m = {s: (a, z) for a, z, s in pv.map_functions(open(d + '/t.map', encoding='latin1').read(), I)}
        r = link(d, {f: f.tree for f in fns})
        for f in fns:
            now = T(I, m, f.sym, f.va, 0, []); f.result(f.tree, 'source', r.get(f, 'none'))
            if value(r.get(f, 'none')) != value(now): print('   rewritten source differs: %-60s %s, %s' % (f.sym[:60], now, r.get(f)), flush=True)
        for f in [f for f in fns if value(f.txt) >= 1 << 20]: fns.remove(f)
        for f in fns:
            if f.kept:
                b = f.kept[1]; t = P.Parser(P.tokens(b[b.index('{'):])).block(); f.pool.append((t, 'kept')); f.pool.append((t, 'kept'))
        print('start: %d functions, sum %d' % (len(fns), sum(f.best for f in fns)), flush=True)
        T_ = [threading.Thread(target=worker, args=(n,)) for n in range(1, jobs + 1)]
        for t in T_: t.start()
        for t in T_: t.join()
    finally: shutil.rmtree(base, ignore_errors=True)
    print('end: %d links, sum %d' % (links[0], sum(f.best for f in fns)))
    for f in fns: print('   %-22s %4d tries  %s' % (f.txt, f.tries, f.sym[:80]))

if __name__ == '__main__': main()
