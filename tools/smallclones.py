"""Many forms of one function in its small link: about 100 forms in 10 seconds, thousands in minutes.

    from smallclones import *
    f = fn('?ParseMesh@')                                  # an open function with a small link in config/context.txt
    for text, score in zip(texts, scores(f, texts)): ...   # each text is a whole definition, f.old is the present one

The forms go into the file as clones next to the original (see tools/cloneclimb.py) and come out of the same link. A text may have
inline helpers of its own in front of the function; {N} in it becomes a number that no other form has. A score is
"S+Rr(ours/retail)" of tools/variants.py and the places that differ. The first line printed is the original's own score: scores()
is worth something only if the unchanged definition gets the same one.

A member that the linker specialises for its callers needs its call in CALLS of tools/cloneclimb.py. Confirm finds with
variants.program() or a full build. BoundsInAreasStack was found this way, with some 30,000 combinations of ways to write and name its values.
"""
import os, re, sys
sys.path.insert(0, 'tools')
import cloneclimb as CC
import context
import variants as VV
from clonetest import fn
from variants import *

def scores(f, texts, per=90, jobs=3, show=12):
    context_row = next((l.split() for l in open(context.OUT) if l.split()[0] == f.sym), None)
    if not context_row: raise SystemExit('no small link for ' + f.sym)
    roots = context.roots(f.sym); name = re.match(r'\?(\w+)@', f.sym)[1]; called = next((v for k, v in CC.CALLS.items() if k in f.sym), None)
    if roots != [f.sym] and not called: raise SystemExit('the link exports callers: CALLS in tools/cloneclimb.py needs an entry')
    V = []
    for i in range(0, len(texts), per):
        body = decl = export = ''; names = []
        for k, t in enumerate(texts[i:i + per], i):
            b, d, s = CC.clone(f, k, t.replace('{N}', str(k))); body += '\n' + b.rstrip('\n') + '\n'; names.append('%s_k%04d' % (name, k))
            if d: decl += '\n' + d.split('//')[0].rstrip()
            if not called: export += '\n#pragma comment( linker, "/EXPORT:%s" )' % s
        e = {f.file: [(f.old, f.old + '\n' + body + export + '\n')]}
        if f.decl: e.setdefault(f.decl[0], []).append((f.decl[1], f.decl[1] + decl))
        for file, text, call in called or []: e.setdefault(file, []).append((text, ''.join(call.replace('{n}', n) + '\n' for n in names) + text))
        V.append((str(i), e))
    def all_clones(image, fs, sym, va, _, out):
        r = [VV.T(image, fs, sym, va, 0, None)]
        for s in fs:
            m = re.match(r'\?%s_k(\d+)@' % name, s)
            if m: o = []; q = VV.T(image, fs, s, va, show, o); r.append('%s=%s %s' % (m[1], q, o[0].strip() if o else ''))
        return ','.join(r)
    pv.diff = all_clones; pv.REF = False; res = {}; first = set()
    files = list(dict.fromkeys([f.file] + [g for _, e in V for g in e if g.endswith('.cpp')]))
    for n, r in pv.run(files, ','.join(context.members(f.file, context_row[3], f.sym)), [(f.sym, f.va)], V, jobs=jobs, export=roots, quiet=True):
        if '=' not in r: print('forms from %s on: %s' % (n, r[:300])); continue
        p = r.split(','); first.add(p[0]); res.update((int(k), v.strip()) for k, v in (x.split('=', 1) for x in p[1:]))
    print('original', ' '.join(sorted(first))); sys.stdout.flush()
    return [res.get(k, '?') for k in range(len(texts))]
