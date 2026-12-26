"""Every single control flow rewrite of every open function, all functions in the same whole-program links.

Usage: python tools/flowmulti.py [-t text in the symbol] [-k kinds] [-m most variants per function] [-j links at once]

Link n holds the n-th variant of each function, so some 40 variants cost one link of 100 seconds. The rewrites are those of
permute.py -k flow (or the kinds given). Prints every variant that comes closer to retail than the present source; the changed
bodies go to build/flow/<function>_<n>.txt. Confirm a result alone (tools/variants.py, program).
"""
import os, random, re, sys
sys.path.insert(0, 'tools')
import permute
from variants import *

def opt(f, d):
    return sys.argv[sys.argv.index(f) + 1] if f in sys.argv else d

def files():
    out = {}
    for f in ALL: out.setdefault(os.path.splitext(os.path.basename(f))[0].lower(), []).append(f)
    return out

OVERLOAD = {'?DrawText@idDeviceContext@@QAAHPBDM': 'const char *text, float textScale', '?AddFile@vxPakMap@@QAA_NPBDI': 'const char *file'}   # which of several
def start(text, sym):
    """where the definition starts that the Xenon build compiles"""
    m = re.match(r'\?(\w+)@(\w+)@@', sym); n = m and '%s::%s' % (m[2], m[1])
    if not n:
        m = re.match(r'\?(\w+)@@Y', sym)
        if not m: return None
        n = m[1]
    c = [m.start() for m in re.finditer(r'(?m)^\w[^\n;]*$', text) if re.search(r'(^|[\s*&])' + re.escape(n) + r'\s*\(', m[0]) and all(t in m[0] for k, t in OVERLOAD.items() if sym.startswith(k))]
    for k, a in reversed(list(enumerate(c))): text = text[:a] + '@@%d@@' % k + text[a:]
    live = re.findall(r'@@(\d+)@@', permute.resolve(text))
    return c[int(live[0])] if len(live) == 1 else None

def variants(sym, kinds, most, seed=1):
    row = next(l.split() for l in open('config/open.txt') if l.split()[-1] == sym)
    c = files().get(row[4].rsplit('.', 1)[0].lower(), []) if row[4] != '?' else ALL
    for f in c:
        text = src(f); i = start(text, sym)
        if i is not None: break
    else: return None
    o = text.index('{', i); e = text.index('\n}', o) + 2; old = text[i:e]; sig = text[i:o]
    try: tree = permute.Parser(permute.tokens(permute.resolve(text[o:e]))).block()
    except ValueError as x: print('cannot read', sym[:60], x); return None
    if text.count(old) != 1: print('not unique:', sym[:60]); return None
    seen = {permute.show(tree, 0)}; V = []; rng = random.Random(seed)
    permute.KINDS = kinds
    for _ in range(4000):
        t = permute.copy(tree); k = permute.mutate(t, rng)
        if not k: continue
        s = permute.show(t, 0)
        if re.sub(r'result\d+', 'result', s) in seen: continue
        seen.add(re.sub(r'result\d+', 'result', s)); V.append((k, [(old, sig + re.sub(r'result\d{4}', 'result1', s).rstrip('\n'))]))
    rng.shuffle(V)
    return f, V[:most]

if __name__ == '__main__':
    kinds = tuple(x for k in opt('-k', 'flow').split(',') for x in (permute.FLOW if k == 'flow' else (k,)))
    E = []; t = opt('-t', '')
    for l in open('config/open.txt'):
        s = l.split()[-1]
        if not re.search(t, s): continue
        r = variants(s, kinds, int(opt('-m', '60')))
        if not r or not r[1]: print('nothing for', s[:70]); continue
        E.append((s, r[0], [('%s%d' % (k, i), e) for i, (k, e) in enumerate(r[1])]))
    print(len(E), 'functions,', sum(len(e[2]) for e in E), 'variants,', max(len(e[2]) for e in E), 'links', flush=True)
    os.makedirs('build/flow', exist_ok=True)
    for s, f, V in E:
        n = re.sub(r'\W+', '_', s)[1:40]
        for k, e in V: open('build/flow/%s_%s.txt' % (n, k), 'w').write(e[0][1])
    if '-n' not in sys.argv: multi(E, jobs=int(opt('-j', '3')))
