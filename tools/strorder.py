"""String literals stand in the image in the order in which the source mentions them. So retail's order shows the order of the functions
in a file and of the statements in a function.

Usage: python tools/strorder.py [link base] [file.obj ...]      strings that stand elsewhere in retail than in ours, with their source lines
       python tools/strorder.py -all file.obj                   the whole list of a file in retail's order
"""
import bisect, collections, glob, os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path.insert(0, 'tools')
import pe
from strorder_lis import rising

args = [a for a in sys.argv[1:] if a[0] != '-']
base = args.pop(0) if args and not args[0].endswith('.obj') else 'build/snap/all_ref'
import warnings; warnings.simplefilter('ignore')
R, I = pe.Image('orig/default.pe'), pe.Image(base + '.pe')

def rdata(im):
    s = [s for s in im.sections if s.name == '.rdata'][0]
    return im.image_base + s.rva, im.read(im.image_base + s.rva, s.vsize)

def content(d, o, wide):
    if wide:
        e = o
        while d[e:e + 2] != b'\0\0' and e < len(d): e += 2
        return d[o:e + 2]
    return d[o:d.index(b'\0', o) + 1]

rlo, rd = rdata(R); ilo, idd = rdata(I)
S = []
for l in open(base + '.map', encoding='latin1'):
    m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\?\?_C@_([01])\S+)\s+([0-9a-f]{8})\s+(?:[fi]\s+)*(\S+)\s*$', l)
    if m and ':' not in m[4]: a = int(m[3], 16); S.append((a, m[4], content(idd, a - ilo, m[2] == '1')))
S.sort()

def places(c):
    """aligned places in retail that hold exactly this string"""
    r, i = [], rd.find(c)
    while i >= 0:
        if i % 4 == 0 and (i == 0 or rd[i - 1] == 0): r.append(rlo + i)
        i = rd.find(c, i + 1)
    return r

FILES = {}
for f in glob.glob('src/**/*.c*', recursive=True): FILES.setdefault(os.path.basename(f).rsplit('.', 1)[0].lower() + '.obj', []).append(f)
FN = re.compile(r'^[A-Za-z_].*?\b((?:\w+::)*~?\w+)\s*\([^;]*$', re.M)

def source(obj):
    """content -> (line, function) of the first mention"""
    r = {}
    for f in FILES.get(obj.lower(), [])[:1]:
        b = open(f, encoding='latin1').read(); starts = [(m.start(), m[1]) for m in FN.finditer(b) if m[1] not in ('if', 'for', 'while', 'switch')]; K = [s[0] for s in starts]
        for m in re.finditer(r'"((?:[^"\\\n]|\\.)*)"', b):
            try: c = m[1].encode('latin1').decode('unicode_escape').encode('latin1') + b'\0'
            except Exception: continue
            i = bisect.bisect_right(K, m.start()) - 1
            r.setdefault(c, (b.count('\n', 0, m.start()) + 1, starts[i][1] if i >= 0 else ''))
    return r

def show(c): return repr(c.replace(b'\0', b'').decode('latin1'))[:52]

if __name__ == '__main__':
    by = collections.OrderedDict()
    for a, o, c in S: by.setdefault(o, []).append((a, c))
    total = 0
    for o, L in by.items():
        if args and o not in args: continue
        P = [(places(c), c) for a, c in L if len(c) > 4]; P = [(p, c) for p, c in P if p]
        single = sorted(p[0] for p, c in P if len(p) == 1); 
        if not single: continue
        mid = single[len(single) // 2]; Q = [(min(p, key=lambda x: abs(x - mid)), c) for p, c in P]
        keep = rising([q[0] for q in Q]); src = source(o); moved = {Q[i] for i in range(len(Q)) if i not in keep}
        order = sorted(Q); total += len(moved)
        where = lambda c: '%5d %s' % src.get(c, (0, '?'))
        if '-all' in sys.argv:
            for a, c in order: print('%08x %s %-44s %s' % (a, '*' if (a, c) in moved else ' ', where(c)[:44], show(c)))
            continue
        if not moved: continue
        print('== %s: %d of %d' % (o, len(moved), len(Q))); last = None
        for i, q in enumerate(order):
            if q not in moved: last = q; continue
            if i and order[i - 1] in moved: pre = ''
            else: pre = '   behind  %s %s\n' % (where(last[1]) if last else '-', show(last[1]) if last else '')
            nxt = next((x for x in order[i + 1:] if x not in moved), None)
            print(pre + '      %08x %-40s %s' % (q[0], where(q[1])[:40], show(q[1])))
            if nxt and (i + 1 == len(order) or order[i + 1] not in moved): print('   before  %s %s' % (where(nxt[1]), show(nxt[1])))
    print(total, 'strings stand elsewhere')
