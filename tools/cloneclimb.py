"""The climb of tools/climb.py with hundreds of candidates per link: each one is a further function next to the original.

Usage: python tools/cloneclimb.py [-t text in the symbol] [-k kinds] [-n candidates per function and link] [-j links at once]
                                  [-h hours] [-s seed] [-base (only test the unchanged clones)] [-m most rewrites per candidate]

A clone Name_kNNN has a declaration of its own and is kept in the link with /INCLUDE. Where the linker folds `this` or a parameter
to a constant because it sees all callers, the clone has to be called like the original: CALLS names a statement for that, behind
which the clones are called too. A function takes part only if its unchanged clone comes out as the original does.
The idea and the first version (clones.py) come from the second helper of 2025-12-25. Finds are kept in build/climb, as climb.py does.
"""
import glob, os, random, re, shutil, sys, threading, time
sys.path.insert(0, 'tools')
import permute as P
import flowmulti as F
import climb
from variants import *
from match import link_key, library_args
opt = F.opt
CALLS = {   # part of the symbol: [(file, text, a call of the clone {n})]; the calls go before every place where the text stands
    '?ProcessUnreliableServer': [('src/framework/async/AsyncClient.cpp', '	ProcessUnreliableServerMessage( msg );', '	{n}( msg );')],
    '?PollLeaderboard@': [('src/framework/Session_menu.cpp', '			int result = xenonSaveGame.PollLeaderboard();', '			xenonSaveGame.{n}();')],
    '?ReadProfileSettings@': [('src/framework/Session.cpp', '			ReadProfileSettings( xenonProfileData );', '			{n}( xenonProfileData );')],
    '?UnlockDynamicBuffers@': [('src/renderer/RenderSystem.cpp', '	renderDevice.UnlockDynamicBuffers();', '	renderDevice.{n}();')],
    '?ResolveOrigin@': [('src/venom/vxSoundEmitter.cpp', '		soundWorld->ResolveOrigin( 0, NULL, soundInArea, 0.0f, 0, origin, this );', '		soundWorld->{n}( 0, NULL, soundInArea, 0.0f, 0, origin, this );')],
    '?BoundsInAreasStack@': [('src/renderer/RenderWorld.cpp', '	BoundsInAreasStack( 0, bounds, areas, &numAreas, maxAreas );', '	{n}( 0, bounds, areas, &numAreas, maxAreas );')],
    '?UploadCubeTexture@': [('src/renderer/Image_load.cpp', '	renderDevice.UploadCubeTexture( this, 0, buffers );', '	renderDevice.{n}( this, 0, buffers );'),
        ('src/renderer/Image_load.cpp', '			renderDevice.UploadCubeTexture( this, miplevel, buffers );', '			renderDevice.{n}( this, miplevel, buffers );'),
        ('src/renderer/Image_load.cpp', '				renderDevice.UploadCubeTexture( this, i - skipMip, faces );', '				renderDevice.{n}( this, i - skipMip, faces );')],
    '?SetModelViewMatrix@': [('src/renderer/draw_common.cpp', '		renderDevice.SetModelViewMatrix( surf->space->modelViewMatrix );', '		renderDevice.{n}( surf->space->modelViewMatrix );'),
        ('src/renderer/tr_render.cpp', '			renderDevice.SetModelViewMatrix( drawSurf->space->modelViewMatrix );', '			renderDevice.{n}( drawSurf->space->modelViewMatrix );')],
    '?R_ParticleDeform@': [('src/renderer/tr_deform.cpp', '		R_ParticleDeform( drawSurf, true );', '		{n}( drawSurf, true );'), ('src/renderer/tr_deform.cpp', '		R_ParticleDeform( drawSurf, false );', '		{n}( drawSurf, false );')],
    '?DrawText@idDeviceContext@@QAAHPBDMH': [('src/ui/EditWindow.cpp', '		dc->DrawText(text, textScale, textAlign, colorWhite, rect, true, (flags & WIN_FOCUS) ? cursorPos : -1, true, &breaks );',
        '		dc->{n}( text, textScale, textAlign, colorWhite, rect, true, (flags & WIN_FOCUS) ? cursorPos : -1, true, &breaks );\n		dc->{n}( text, textScale, textAlign, colorWhite, rect, cursorPos > 3 );')],
    '?HandleSaveGameMenuCommand@': [('src/framework/Session_menu.cpp', '		if ( HandleSaveGameMenuCommand( args, icmd ) ) {', '		{n}( args, icmd );')],
}
ACCESS = {'U': 'Q', 'M': 'I', 'E': 'A'}

def declaration(f):
    """(header or source, text of the declaration) of a member function; None for a free function"""
    m = re.match(r'\?(\w+)@(\w+)@@', f.sym)
    if not m: return None
    name, cls = m[1], m[2]
    params = f.sig.count(',')
    for h in [f.file] + glob.glob('src/**/*.h', recursive=True):
        t = src(h)
        for c in re.finditer(r'(?m)^(?:class|struct)\s+%s\b[^;{]*\{' % cls, t):
            e = t.find('\n};', c.end()); b = t[c.end():e]
            D = [x for x in re.finditer(r'(?m)^[ \t]+[^\n;(){}/#]*[\s*&]%s\s*\([^;{]*;' % re.escape(name), b)]
            for k, v in F.OVERLOAD.items():
                if f.sym.startswith(k): D = [x for x in D if '(' + re.sub(r'\s+', '', v.split(',')[0]) in re.sub(r'\s+', '', x[0])] or D
            D = [x[0] for x in D if x[0].split('//')[0].count(',') == params] or [x[0] for x in D]
            if D: return h.replace('\\', '/'), D[-1] if len(D) > 1 else D[0]
    return None

def clone(f, k, text):
    """the definition under another name, its declaration and its symbol"""
    name = re.match(r'\?(\w+)@', f.sym)[1]; nn = '%s_k%04d' % (name, k)
    own = not any(f.sym.startswith(x) for x in F.OVERLOAD)   # a call of an overloaded name inside means the other function
    p = re.search(r'\b%s\s*\(' % re.escape(name), text).start()
    q = text.index('{', p); body = text[:p] + nn + text[p + len(name):q] + (re.sub(r'(?<![\w.>:])%s(\s*\()' % re.escape(name), nn + r'\1', text[q:]) if own else text[q:])  # recursion
    if not f.decl: body = re.sub(r'^static\s+', '', body)
    d = f.decl and re.sub(r'\b%s(\s*\()' % re.escape(name), nn + r'\1', re.sub(r'\bvirtual\s+', '', f.decl[1]), count=1)
    m = re.match(r'\?(\w+)@(\w+)@@(\w)(.*)$', f.sym)
    s = '?%s@%s@@%s%s' % (nn, m[2], ACCESS.get(m[3], m[3]), m[4]) if m else '?' + nn + f.sym[1 + len(name):]
    return body, d, s

def link(d, C):
    """C: [(function, [definition text, ...])]; returns {function: [score text or None, ...]}, and the originals' scores"""
    txt, S = {}, []
    get = lambda f: txt[f] if f in txt else src(f)
    k = 0
    for f, L in C:
        add, dl, names = '', '', []
        for i, b in enumerate(L):
            body, dd, s = clone(f, k, b); k += 1
            add += '\n' + body.rstrip('\n') + '\n'; dl += '\n' + dd.split('//')[0].rstrip() if dd else ''; S.append((f, i, s)); names.append(re.match(r'\?(\w+)@', s)[1])
        t = get(f.file); txt[f.file] = t.replace(f.old, f.old + '\n' + add, 1)
        if f.decl: h, o = f.decl; t = get(h); txt[h] = t.replace(o, o + dl, 1)
        for part, places in CALLS.items():
            if part in f.sym:
                for cf, st, call in places:
                    t = get(cf); assert st in t, (part, cf)
                    txt[cf] = t.replace(st, ''.join(call.replace('{n}', x) + '\n' for x in names) + st)
                f.called = True
    heads = [f for f in txt if f.endswith('.h')]
    def put(f):
        crlf = b'\r\n' in open(f, 'rb').read(); os.remove(d + '/' + f)
        open(d + '/' + f, 'wb').write((txt[f].replace('\n', '\r\n') if crlf else txt[f]).encode('latin1'))
    for f in txt: put(f)
    objs, dead = {}, set()
    try:
        for f in [f for f in txt if not f.endswith('.h')]:
            o = os.path.abspath(d + '/' + f.replace('/', '_') + '.obj')
            fl = [x.replace(ROOT + os.sep + 'src', os.path.abspath(d + '/src')) for x in pv.cc.FLAGS]
            if not heads: fl += pv.cc.pch_flags(f, 'src/idLib' in f)
            for _ in range(80):
                rc, tx = pv.xdk.run('cl', fl + (['/D__IDLIB__'] if 'src/idLib' in f else []) + ['/Fo' + o, os.path.abspath(d + '/' + f)], cwd=ROOT, timeout=1200)
                if not rc: objs[f] = o; break
                L = txt[f].split('\n'); bad = set()
                for m in re.finditer(r'\((\d+)\) : (?:fatal )?error', tx):
                    z = next((z for z in range(min(int(m[1]), len(L)) - 1, -1, -1) if re.match(r'\w[^;]*_k\d{4}\s*\(', L[z])), None)
                    if z is not None and '}' not in L[z:int(m[1]) - 1]: bad.add(z)
                if not bad: print('ERR', f, ' / '.join([l for l in tx.split('\n') if 'error' in l][:3])[:500], file=sys.stderr, flush=True); break
                for z in sorted(bad, reverse=True):
                    e = z
                    while L[e] != '}': e += 1
                    n = re.search(r'\w+_k\d{4}', L[z])[0]; dead.add(n); L[z:e + 1] = [''] * (e + 1 - z)
                    L = ['' if re.search(r'\b%s\b' % n, l) else l for l in L]
                txt[f] = '\n'.join(L); put(f)
        S = [x for x in S if re.match(r'\?(\w+)@', x[2])[1] not in dead and x[0].file in objs]
        pairs = [(pv.cc.obj_path(f), objs.get(f) or pv.snap(pv.cc.obj_path(f))) for f in ALL]; pairs.sort(key=lambda x: link_key(x[0]))
        open(d + '/t.rsp', 'w').write('\n'.join('"%s"' % o for _, o in pairs) + ''.join('\n/INCLUDE:' + s for f, _, s in S if not getattr(f, 'called', False)))
        for e in ('pe', 'exe', 'map'):
            if os.path.exists(d + '/t.' + e): os.remove(d + '/t.' + e)
        _, tx = pv.xdk.run('link', ['/nologo', '/LTCG', '/NODEFAULTLIB', '/FORCE:UNRESOLVED', '/IGNORE:4006,4088,4102,4197', '/OPT:REF', '/OPT:ICF'] + library_args()
                           + ['/OUT:t.exe', '/MAP:t.map', '@t.rsp'], cwd=os.path.abspath(d), timeout=5000)
        if not os.path.exists(d + '/t.pe'): print('LINK', tx[-300:], flush=True); return {}, {}
        I = pv.pe.Image(d + '/t.pe'); fs = {s: (a, z) for a, z, s in pv.map_functions(open(d + '/t.map', encoding='latin1').read(), I)}
        R = {f: [None] * len(L) for f, L in C}
        for f, i, s in S: R[f][i] = T(I, fs, s, f.va, 0, [])
        return R, {f: T(I, fs, f.sym, f.va, 0, []) for f, _ in C}
    finally:
        for f in txt: os.remove(d + '/' + f); os.link(f, d + '/' + f)

def main():
    P.KINDS = tuple(x for k in opt('-k', climb.NATURAL).split(',') for x in (P.FLOW if k == 'flow' else (k,)))
    os.makedirs(climb.OUT, exist_ok=True); jobs = int(opt('-j', '3')); per = int(opt('-n', '20')); end = time.time() + 3600 * float(opt('-h', '2'))
    fns = []
    for l in open('config/open.txt'):
        if not re.search(opt('-t', ''), l.split()[-1]): continue
        f = climb.Fn(l)
        if not f.file: print('   cannot read', l.split()[-1][:70]); continue
        f.decl = declaration(f)
        if re.match(r'\?\w+@\w+@@', f.sym) and not f.decl: print('   no declaration', f.sym[:70]); continue
        fns.append(f)
    base = 'build/cclimb%d' % os.getpid(); lock = threading.Lock(); rnd = random.Random(int(opt('-s', '1'))); n = [0, 0]
    def tree(k):
        d = '%s/w%d' % (base, k); os.makedirs(d); pv.tree(d)
        for g in glob.glob('build/xdksamples/*'):
            os.makedirs(d + '/build/xdksamples', exist_ok=True); os.link(g, d + '/' + g.replace('\\', '/'))
        return d
    SI = pv.pe.Image('build/snap/all_ref.pe'); SF = {s: (a, z) for a, z, s in pv.map_functions(open('build/snap/all_ref.map', encoding='latin1').read(), SI)}
    try:
        d = tree(0); R, O = link(d, [(f, [f.old, f.body(f.tree)]) for f in fns]); live = []
        for f in fns:
            a, b = (R.get(f) or [None, None]); o = O.get(f)
            now = T(SI, SF, f.sym, f.va, 0, []); ok = a is not None and a == b and (climb.value(a) <= climb.value(now) + 2 or '-any' in sys.argv)   # as in the last full build
            print('%s %-70s original %s, clone %s, rewritten clone %s' % ('  ' if ok else '- ', f.sym[:70], now if o == now else now + ' (here %s)' % o, a, b), flush=True)
            if ok: f.words = int(re.search(r'/(\d+)\)', b)[1]); f.result(f.tree, 'source', b); live.append(f)
        if '-base' in sys.argv: return
        for f in live:
            if f.kept:
                b = f.kept[1]; t = P.Parser(P.tokens(b[b.index('{'):])).block(); f.pool += [(t, 'kept')] * 3
        print('start: %d functions, sum %d' % (len(live), sum(f.best for f in live)), flush=True)
        def worker(k):
            d = tree(k)
            while time.time() < end:
                with lock:
                    todo = [f for f in live if f.best]
                    if not todo: return
                    c = [(f, [f.candidate(rnd) for _ in range(max(2, min(per, 60000 // f.words)))]) for f in todo]
                R, _ = link(d, [(f, [f.body(t) for t, _ in L]) for f, L in c])
                with lock:
                    n[0] += 1
                    for f, L in c:
                        for (t, did), r in zip(L, R.get(f, [])):
                            if r and r != 'missing': n[1] += 1; f.result(t, did, r)
                    if n[0] % 5 == 0: print('%s link %d, %d candidates, sum %d' % (time.strftime('%H:%M'), n[0], n[1], sum(f.best for f in live)), flush=True)
        W = [threading.Thread(target=worker, args=(k,)) for k in range(1, jobs + 1)]
        for w in W: w.start()
        for w in W: w.join()
        print('end: %d links, %d candidates' % tuple(n))
        for f in live: print('   %-22s %5d tries  %s' % (f.txt, f.tries, f.sym[:80]))
    finally: shutil.rmtree(base, ignore_errors=True)

if __name__ == '__main__': main()
