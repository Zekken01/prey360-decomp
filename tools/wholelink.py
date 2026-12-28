"""Links the whole program with changed sources and says which functions then stand elsewhere, or stand right, compared with the last full build.

    from wholelink import *
    wl([('name', {'src/a.cpp': [(old text, new text)]}), ('other', {'src/b.h': 'the complete new text', 'src/new.cpp': []})], also=['src/user.cpp'])

or, for the uncommitted state of the tree:  python tools/wholelink.py <name>

Two minutes per link, several at once. For questions of order: calls that leave no code, places of definitions, objects that retail links without
a trace. A source file that is not in config/files_*.txt is added to the link. A changed header only reaches the files that are named (also=);
these are then compiled without the precompiled header, which moves many functions and changes some. Judge the code only, and only beside a
link whose header has nothing but one more empty line.
Each link stays as build/wl/<name>/t.pe and t.map for the other tools (codealign.py, rdiff.py, sidelist.py take it as link base).
"""
import glob, os, re, shutil, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path.insert(0, 'tools'); os.environ['MSYS2_ARG_CONV_EXCL'] = '*'
import cc, pv, xdk
from variants import ALL, src
from match import link_key, library_args
INIT = 0x82910000       # behind it stand the static initialisers and the libraries' rest


def places(base):
    """what tools/codealign.py reports for a link, without addresses of ours, so that two links can be compared"""
    r = set()
    for l in subprocess.run([sys.executable, 'tools/codealign.py', base], capture_output=True, text=True).stdout.split('\n'):
        if l.startswith('--'): continue
        for side, x in zip(('retail', 'ours'), l.partition('|')[::2]):
            q = x.split()
            if len(q) >= 3 and int(q[0], 16) < INIT: r.add((side, q[0] if side == 'retail' else '', q[1], q[2]))
    return r


def one(name, subs, also=()):
    d = 'build/wl/' + re.sub(r'\W', '_', name); shutil.rmtree(d, ignore_errors=True); os.makedirs(d + '/build/xdksamples'); pv.tree(d)
    for g in glob.glob('build/xdksamples/*'): os.link(g, d + '/' + g.replace('\\', '/'))
    for f, ss in subs.items():
        raw = open(f, 'rb').read().decode('latin1') if os.path.exists(f) else ''; t = raw.replace('\r\n', '\n')
        if isinstance(ss, str): t = ss
        else:
            for a, b in ss:
                if t.count(a) != 1: return 'SKIP %d %r' % (t.count(a), a[:60])
                t = t.replace(a, b)
        if os.path.exists(d + '/' + f): os.remove(d + '/' + f)      # a hard link: never write through it
        open(d + '/' + f, 'wb').write((t.replace('\n', '\r\n') if '\r\n' in raw else t).encode('latin1'))
    new = [f for f in subs if f.endswith('.cpp') and f not in ALL]; todo = [f for f in ALL + new if f in subs or f in also]

    def comp(s):
        o = os.path.abspath(d + '/' + s.replace('/', '_') + '.obj'); lib = 'src/idLib' in s
        fl = [x.replace(ROOT + os.sep + 'src', os.path.abspath(d + '/src')) for x in cc.FLAGS] + ([] if any(f.endswith('.h') for f in subs) else cc.pch_flags(d + '/' + s, lib))   # it is made from this tree's headers
        rc, txt = xdk.run('cl', fl + (['/D__IDLIB__'] if lib else []) + ['/Fo' + o, os.path.abspath(d + '/' + s)], cwd=ROOT, timeout=600)
        return 'ERR ' + ' / '.join([l for l in txt.split('\n') if 'error' in l][:3])[-400:] if rc else o
    with ThreadPoolExecutor(8) as ex: objs = list(ex.map(comp, todo))
    for o in objs:
        if o.startswith('ERR'): return o
    pairs = [(cc.obj_path(s), o) for s, o in zip(todo, objs)] + [(cc.obj_path(c), pv.snap(cc.obj_path(c))) for c in ALL if c not in todo]
    pairs.sort(key=lambda x: link_key(x[0])); rsp = os.path.abspath(d + '/t.rsp'); open(rsp, 'w').write('\n'.join('"%s"' % o for _, o in pairs))
    _, txt = xdk.run('link', ['/nologo', '/LTCG', '/NODEFAULTLIB', '/FORCE:UNRESOLVED', '/IGNORE:4006,4088,4102,4197', '/OPT:REF', '/OPT:ICF'] + library_args() +
                     ['/OUT:t.exe', '/MAP:t.map', '@' + rsp], cwd=os.path.abspath(d), timeout=1800)
    shutil.rmtree(d + '/src', ignore_errors=True)
    if not os.path.exists(d + '/t.pe'): return 'LINK ' + txt[-300:]
    now = places(d + '/t')
    return '\n'.join(['   right now:  %s %s %s %s' % x for x in sorted(BASE - now)] + ['   wrong now:  %s %s %s %s' % x for x in sorted(now - BASE)]) or '   no change'


def wl(variants, jobs=4, also=()):
    global BASE
    BASE = places('build/snap/all_ref')
    with ThreadPoolExecutor(jobs) as ex:
        for (name, _), r in zip(variants, ex.map(lambda v: one(v[0], v[1], also), variants)): print('## %s\n%s' % (name, r)); sys.stdout.flush()


if __name__ == '__main__':
    if len(sys.argv) != 2: sys.exit(__doc__)
    L = subprocess.run(['git', 'status', '--porcelain', '--', 'src'], capture_output=True, text=True).stdout.split('\n')
    wl([(sys.argv[1], {l[3:]: [] for l in L if l.endswith('.cpp')})])
