"""Puts functions back to the place they have in the 2006 source (the finished Mac and Windows decompilations in ../prey-decomp).

Usage: python tools/order06.py [-w] [file.cpp ...] [-f function ...]

Without -w it lists the functions that stand elsewhere than in both 2006 versions. With -w each of them (or only the ones after -f) moves,
with the comment above it, behind the function that precedes it in the 2006 file.
"""
import glob, os, re, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path.insert(0, 'tools')
G = '../prey-decomp'
HEAD = re.compile(r'^(?!\s|#|//|/\*|\}|\{|extern|typedef|return|else|if\b|struct|class|enum|union|namespace)[^\n;=]*?\b((?:\w+::)*(?:~?\w+|operator[^\s(]*))\s*\(')
SKIP = ('CLASS_DECLARATION', 'END_CLASS', 'EVENT', 'idCVar', 'ABSTRACT_DECLARATION')


def chunks(t):
    """[(name#n, first line, line behind the last)] of the function definitions, with the comment that stands directly above"""
    L = t.split('\n'); r = []; i = 0; seen = {}; depth_if = 0
    while i < len(L):
        if L[i].lstrip().startswith('/*') and '*/' not in L[i]:    # a comment block is no code
            while i < len(L) and '*/' not in L[i]: i += 1
            i += 1; continue
        m = HEAD.match(L[i])
        if m and m[1] not in SKIP:
            j = i
            while j < len(L) and j < i + 40 and '{' not in L[j] and ';' not in L[j].split('//')[0]: j += 1
            if j < len(L) and '{' in L[j] and ';' not in L[j].split('{')[0]:
                if '}' in L[j] and L[j].count('{') == L[j].count('}'): e = j + 1
                else:
                    e = j + 1
                    while e < len(L) and not L[e].startswith('}'): e += 1
                    e += 1
                s = i
                while s > 0 and L[s - 1].startswith('//'): s -= 1
                if s > 0 and L[s - 1].rstrip().endswith('*/') and not L[s - 1].startswith('#'):
                    k = s - 1
                    while k >= 0 and not L[k].lstrip().startswith('/*'): k -= 1
                    if k >= 0: s = k
                n = m[1]; seen[n] = seen.get(n, 0) + 1; r.append(('%s#%d' % (n, seen[n]), s, e)); i = e; continue
        i += 1
    return r


def tree(b): return {os.path.basename(p).lower(): p for p in subprocess.run(['git', '-C', G, 'ls-tree', '-r', '--name-only', 'origin/' + b], capture_output=True, text=True).stdout.split('\n') if p.endswith('.cpp')}
TREES = None


def originals(f):
    global TREES
    if TREES is None: TREES = {b: tree(b) for b in ('windows-1.4', 'mac-1.2')}
    k = os.path.basename(f).lower()
    for b in TREES:
        if k in TREES[b]:
            t = subprocess.run(['git', '-C', G, 'show', 'origin/%s:%s' % (b, TREES[b][k])], capture_output=True).stdout.decode('latin1').replace('\r', '')
            yield b, [c[0] for c in chunks(t)]


def rising(v):
    from strorder_lis import rising as r
    return r(v)


def moved(t, order):
    ours = [c[0] for c in chunks(t)]; P = {x: i for i, x in enumerate(order)}; q = [x for x in ours if x in P]; keep = rising([P[x] for x in q])
    return [x for i, x in enumerate(q) if i not in keep]


def conditional(L, s, e):
    """a chunk that is not balanced in #if/#endif can't move"""
    d = 0
    for l in L[s:e]:
        if re.match(r'\s*#\s*if', l): d += 1
        if re.match(r'\s*#\s*endif', l): d -= 1
        if d < 0: return True
    return d != 0


def put(t, name, order):
    C = {c[0]: c for c in chunks(t)}; L = t.split('\n')
    if name not in C: return t, 'not found'
    _, s, e = C[name]
    if conditional(L, s, e): return t, 'crosses #if'
    i = order.index(name); before = next((x for x in reversed(order[:i]) if x in C and x != name), None)
    after = next((x for x in order[i + 1:] if x in C), None)
    body = L[s:e]
    if before: at = C[before][2]
    elif after: at = C[after][1]
    else: return t, 'no neighbour'
    # an #endif directly behind the neighbour belongs to it
    k = at
    while before and k < len(L) and re.match(r'\s*#\s*(endif|else|if)', L[k]) and re.match(r'\s*#\s*endif', L[k]): k += 1; at = k
    blank = 0
    while s - 1 - blank >= 0 and L[s - 1 - blank] == '' and blank < 2: blank += 1
    piece = ([''] * max(blank, 1) + body) if before else (body + [''] * max(blank, 1))
    if at >= e: L[at:at] = piece; del L[s - blank:e]
    else: del L[s - blank:e]; L[at:at] = piece
    return '\n'.join(L), 'behind ' + str(before) if before else 'before ' + str(after)


if __name__ == '__main__':
    a = sys.argv[1:]; w = '-w' in a; only = a[a.index('-f') + 1:] if '-f' in a else None
    files = [x for x in (a[:a.index('-f')] if '-f' in a else a) if x[0] != '-'] or sorted(glob.glob('src/**/*.cpp', recursive=True))
    for f in files:
        b = open(f, encoding='latin1', newline='').read(); crlf = '\r\n' in b; t = b.replace('\r\n', '\n')
        res = [(moved(t, o), o, v) for v, o in originals(f)]
        if not res or not all(r[0] for r in res): continue
        m, o, v = min(res, key=lambda r: len(r[0]))
        print('%s (%s): %s' % (f, v, ', '.join(x.replace('#1', '') for x in m)))
        if not w: continue
        for x in m:
            if only and x.split('#')[0] not in only: continue
            t, how = put(t, x, o); print('    %s: %s' % (x, how))
        open(f, 'w', encoding='latin1', newline='').write(t.replace('\n', '\r\n') if crlf else t)
