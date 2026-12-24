"""Try source variants of functions in whole-program links, without changing the source files.

    from variants import *
    program('src/a.cpp', [(symbol, retail address)], [('name', [(old text, new text)]), ('other', {'src/b.cpp': [(old, new)]})])

Each variant compiles the changed files and links the program as retail was (from main, /OPT:REF, retail's object order; about
a minute and a half). The result per function is "S+Rr(ours/retail)": S instructions differ in structure, R only in registers,
b branches go elsewhere, then the lengths. A changed header only reaches the files of the variant, so test header changes with a full build.

    quick(symbol, [('name', [(old, new)])])

does the same for one open function in the small link that tools/context.py found for it, in seconds. It refuses functions
without one. Confirm what it finds with program() or a full build.
"""
import difflib, os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path.insert(0, 'tools')
import pv, vmx
from near2 import dis

ALL = [f for l in ('idlib', 'engine', 'game') for f in open('config/files_%s.txt' % l).read().split()]


def src(f):
    return open(f, encoding='latin1', newline='').read().replace('\r\n', '\n')


def _key(x):
    y = re.sub(r'0x8[0-9a-f]{7}', 'A', x)
    y = re.sub(r'\br(\d+)\b', lambda m: m[0] if m[1] == '1' else 'r', y); y = re.sub(r'\bv\d+\b', 'v', y)
    return re.sub(r'-?0x[0-9a-f]+|(?<![rf\w])-?\d+', '#', y)


def _regs(x):
    return re.findall(r'\b[rfv]\d+\b', x)


def code(im, a, n):
    """the instructions of a function; words of a jump table (addresses inside the function) as .case <offset>"""
    L = []
    for i in range(0, n - n % 4, 4):
        b = im.read(a + i, 4); w = int.from_bytes(b, 'big')
        L.append('.case %x' % (w - a) if a <= w < a + n and not w & 3 else vmx.dis(w) or dis(b, a + i).strip())
    return L


def T(image, fs, sym, va, show, out):
    if sym not in fs: return 'missing'
    zero = lambda L: L[:max([i for i, x in enumerate(L) if not x.startswith('.long') or not re.match(r'\.long (0x)?0+$', x)] + [-1]) + 1]
    v = int(va, 16); A = zero(code(image, *fs[sym])); B = zero(code(pv.R, v, pv.SZ[va])); k = r = 0; sp = []
    for op, i, j, p, q in difflib.SequenceMatcher(None, [_key(x) for x in A], [_key(x) for x in B], False).get_opcodes():
        if op == 'equal':
            d = [z for z in range(j - i) if _regs(A[i + z]) != _regs(B[p + z])]; r += len(d); sp += ['%05x' % ((v + 4 * (p + z)) & 0xfffff) for z in d]
        else:
            k += max(j - i, q - p); sp.append('%05x:%d/%d' % ((v + 4 * p) & 0xfffff, j - i, q - p))
    b = 0
    if not k:   # same structure: do the branches inside the function go to the same places?
        rel = lambda L, at: [int(m[1], 16) - at if m and at <= int(m[1], 16) < at + 4 * len(L) else None for m in (re.search(r'^b.*?(0x8[0-9a-f]{7})$', x) for x in L)]
        d = [i for i, (x, y) in enumerate(zip(rel(A, fs[sym][0]), rel(B, v))) if x != y]; b = len(d); sp += ['b%05x' % ((v + 4 * i) & 0xfffff) for i in d]
    if show: out.append('     ' + ' '.join(sp[:show]))
    return '%d+%dr%s(%d/%d)' % (k, r, '+%db' % b if b else '', len(A), len(B))


def program(files, syms, variants, jobs=4, show=0, quiet=False):
    pv.diff = T; pv.REF = True; fs = [files] if isinstance(files, str) else list(files)
    fs += [g for g in dict.fromkeys(g for _, v in variants if isinstance(v, dict) for g in v) if g.endswith('.cpp') and g not in fs]
    return pv.run(fs, ','.join(x for x in ALL if x not in fs), syms, variants, jobs=jobs, export=False, show=show, quiet=quiet)


def quick(sym, variants, jobs=8, show=0, quiet=False, near=None):
    """Variants of one open function in its small link (config/context.txt). Texts belong to the function's own file.
    near=(file, context name): a link that is only close to the whole program; compare with the 'base' of the same run."""
    import context
    if near:
        l = next(x for x in open('config/open.txt') if sym in x.split()[-1]).split(); pv.diff = T; pv.REF = False
        return pv.run([near[0]], ','.join(context.members(near[0], near[1], l[-1])), [(l[-1], l[2])], variants, jobs=jobs, export=True, show=show, quiet=quiet)
    for l in open('config/context.txt'):
        q = l.split()
        if sym in q[0]: break
    else: raise SystemExit('no small link for ' + sym)
    sym, f, name = q[0], q[1], q[3].strip()
    va = next(x.split()[2] for x in open('config/open.txt') if x.split()[-1] == sym)
    pv.diff = T; pv.REF = False
    return pv.run([f], ','.join(context.members(f, name, sym)), [(sym, va)], variants, jobs=jobs, export=context.roots(sym), show=show, quiet=quiet)
