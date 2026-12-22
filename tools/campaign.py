"""Try source variants on every near-miss function at once.

One full link takes minutes however many functions changed, so each round gives every near-miss function
its next variant (tools/localorder.py lists them), compiles a copy of the source tree in build/camp,
links it as retail was linked and records how many instructions of each function still differ.

Usage: python tools/campaign.py start [max diffs]   choose functions and list their variants
       python tools/campaign.py run [rounds]        run the next rounds (resumable)
       python tools/campaign.py report              best variant per function
       python tools/campaign.py apply [min gain]    write variants that match exactly, or gain, into src
"""
import difflib, json, os, re, shutil, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cc, pe, ppcmask, xdk
from concurrent.futures import ThreadPoolExecutor
from cmp import retail_len
from findcode import map_functions
from localorder import function, mutations
from match import ROOT, ORIG, _link

CAMP = os.path.join(ROOT, 'build', 'camp')
STATE = os.path.join(CAMP, 'state.json')
OBJ = os.path.join(CAMP, 'obj')


def read(p):
    return open(p, encoding='latin1', newline='').read().replace('\r\n', '\n')


def load():
    return json.load(open(STATE))


def save(st):
    json.dump(st, open(STATE + '.new', 'w'))
    os.replace(STATE + '.new', STATE)


def sources():
    out = []
    for l in ('idlib', 'game', 'engine'):
        out += [f for f in open(os.path.join(ROOT, 'config', 'files_%s.txt' % l)).read().split()]
    return out


def differ(img, funcs, o, sym, va):
    """Differing instructions of our sym against retail at va, aligned; None if the link lacks it."""
    if sym not in funcs:
        return None
    a, n = funcs[sym]
    code = img.read(a, n)
    while code.endswith(b'\0\0\0\0'):
        code = code[:-4]
    rc = o.read(va, retail_len(o, va, len(code)))
    A, B = ppcmask.mask_words(code), ppcmask.mask_words(rc)
    if A == B:
        return 0
    A = [A[i:i + 4] for i in range(0, len(A), 4)]
    B = [B[i:i + 4] for i in range(0, len(B), 4)]
    if len(A) == len(B):
        d = sum(x != y for x, y in zip(A, B))
        if d < 12:
            return d
    return max(1, sum(max(i2 - i1, j2 - j1) for t, i1, i2, j1, j2 in
                      difflib.SequenceMatcher(None, A, B, autojunk=False).get_opcodes() if t != 'equal'))


def start(maxd):
    shutil.rmtree(CAMP, ignore_errors=True)
    os.makedirs(CAMP)
    where = {}
    mp = open(os.path.join(ROOT, 'build', 'link', 'all_plain.map'), encoding='latin1').read()
    for l in mp.splitlines():
        p = l.split()
        if len(p) >= 5 and p[3] == 'f':
            where[p[1]] = p[-1]
    srcs, objs = sources(), {}
    for s in srcs:
        objs.setdefault(os.path.splitext(os.path.basename(s))[0].lower(), []).append(s)
    st, texts, lost = {'round': 0, 'funcs': {}}, {}, 0
    for l in open(os.path.join(ROOT, 'config', 'worklist_all.txt')):
        d, n, rn, va, sym = l.split(None, 4)
        sym = sym.strip()
        if int(d) > maxd or sym not in where or '$' in sym or '__' in sym[:4]:
            continue
        found = None
        for s in objs.get(os.path.splitext(where[sym])[0].lower(), []):
            t = texts.setdefault(s, read(os.path.join(ROOT, s)))
            sp = function(t, sym)
            if len(sp) == 1:
                found = (s, t[sp[0][0]:sp[0][1]])
        if not found:
            lost += 1
            continue
        f = found[1]
        seen, var = {f}, []
        for name, g in mutations(f):
            if name.startswith(('unused', 'two unused')) or g in seen:
                continue
            seen.add(g)
            var.append([name, g])
        if var:
            st['funcs'][sym] = {'src': found[0], 'va': va, 'text': f, 'var': var, 'res': {}, 'base': None}
    save(st)
    c = [len(f['var']) for f in st['funcs'].values()]
    print('%d functions, %d without a single source function; variants: %d total, %d most' % (len(c), lost, sum(c), max(c)))


def one_round(st, k):
    """k = -1 links the source as it is; round k gives each function its variant k."""
    t0 = time.time()
    tree = os.path.join(CAMP, 'src')
    if not os.path.exists(tree):
        shutil.copytree(os.path.join(ROOT, 'src'), tree)
    todo = {}
    for sym, f in st['funcs'].items():
        if k < 0 or k < len(f['var']):
            todo.setdefault(f['src'], []).append(sym)
    objs, changed = {}, []
    for s in sources():
        objs[s] = cc.obj_path(os.path.join(ROOT, s))
    used, bad = {}, {}

    def build(s):
        syms = list(todo[s])
        base = read(os.path.join(ROOT, s))
        dst = os.path.join(CAMP, s)
        obj = os.path.join(OBJ, os.path.splitext(s)[0] + '.obj')
        os.makedirs(os.path.dirname(obj), exist_ok=True)
        idl = ['/D__IDLIB__'] if '/idLib/' in s else []
        for _ in range(12):
            t = base
            for y in syms:
                f = st['funcs'][y]
                if t.count(f['text']) == 1:
                    t = t.replace(f['text'], f['var'][k][1])
            open(dst, 'w', encoding='latin1', newline='').write(t)
            if os.path.exists(obj):
                os.remove(obj)
            rc, txt = xdk.run('cl', cc.FLAGS + idl + ['/Fo' + obj, os.path.abspath(dst)], cwd=ROOT, timeout=400)
            if rc == 0 and os.path.exists(obj):
                break
            # drop the functions that hold the errors; all of them when none can be told
            spans = []
            for y in syms:
                i = t.find(st['funcs'][y]['var'][k][1])
                spans.append((t.count('\n', 0, i) + 1, t.count('\n', 0, i + len(st['funcs'][y]['var'][k][1])) + 1, y))
            err = [int(x) for x in re.findall(r'\((\d+)\) : (?:fatal )?error', txt)]
            drop = {y for a, b, y in spans for e in err if a <= e <= b} or set(syms)
            for y in drop:
                bad[y] = True
            syms = [y for y in syms if y not in drop]
            if not syms:
                obj = None
                break
        open(dst, 'w', encoding='latin1', newline='').write(base)
        used[s] = syms
        return s, obj

    if k >= 0:
        with ThreadPoolExecutor(12) as ex:
            for s, obj in ex.map(build, list(todo)):
                if obj:
                    objs[s] = obj
                    changed += used[s]
    else:
        changed = list(st['funcs'])
    t1 = time.time()
    d = os.path.join(CAMP, 'link')
    os.makedirs(d, exist_ok=True)
    rsp = os.path.join(d, 'camp.rsp')
    open(rsp, 'w').write('\n'.join('"%s"' % os.path.abspath(x) for x in objs.values()))
    img, mp = _link('camp', d, rsp, ['/ENTRY:main'], ref=True)
    funcs = {s: (a, n) for a, n, s in map_functions(mp, img)}
    o = pe.Image(ORIG)
    won = 0
    for y in changed:
        f = st['funcs'][y]
        r = differ(img, funcs, o, y, int(f['va'], 16))
        if k < 0:
            f['base'] = r
        else:
            f['res'][str(k)] = r
            won += r == 0
    for y in bad:
        st['funcs'][y]['res'][str(k)] = None
    better = sum(1 for y in changed if k >= 0 and st['funcs'][y]['res'][str(k)] is not None and
                 st['funcs'][y]['base'] is not None and st['funcs'][y]['res'][str(k)] < st['funcs'][y]['base'])
    print('round %d: %d functions changed, %d did not compile, %d better, %d match; compile %ds link %ds' % (
        k, len(changed), len(bad), better, won, t1 - t0, time.time() - t1), flush=True)


def run(n):
    st = load()
    if st['round'] == 0:
        one_round(st, -1)
        save(st)
    for _ in range(n):
        k = st['round']
        if not any(k < len(f['var']) for f in st['funcs'].values()):
            print('no variants left')
            break
        one_round(st, k)
        st['round'] = k + 1
        save(st)


def best(f):
    r = [(v, int(k)) for k, v in f['res'].items() if v is not None]
    return min(r) if r else None


def report():
    st, rows = load(), []
    for y, f in st['funcs'].items():
        b = best(f)
        if b and f['base'] is not None and b[0] < f['base']:
            rows.append((b[0], f['base'], f['var'][b[1]][0], y))
    for r in sorted(rows):
        print('%4d (was %d)  %-28s %s' % r)
    print('%d of %d functions improved after %d rounds' % (len(rows), len(st['funcs']), st['round']))


def apply(gain):
    st, texts, n = load(), {}, 0
    for y, f in st['funcs'].items():
        b = best(f)
        if not b or f['base'] is None or b[0] >= f['base'] or (b[0] and f['base'] - b[0] < gain):
            continue
        p = os.path.join(ROOT, f['src'])
        raw = open(p, encoding='latin1', newline='').read()
        t = texts.setdefault(p, [raw.replace('\r\n', '\n'), '\r\n' in raw])
        if t[0].count(f['text']) == 1:
            t[0] = t[0].replace(f['text'], f['var'][b[1]][1])
            n += 1
    for p, (t, crlf) in texts.items():
        open(p, 'w', encoding='latin1', newline='').write(t.replace('\n', '\r\n') if crlf else t)
    print('%d functions changed in %d files' % (n, len(texts)))


if __name__ == '__main__':
    cmd, arg = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else None
    {'start': lambda: start(arg or 40), 'run': lambda: run(arg or 1), 'report': report,
     'apply': lambda: apply(arg or 3)}[cmd]()
