"""Find which local declarations give retail's operand order.

LTCG orders the operands of commutative instructions (add, lwzx, stwx, mullw...) by the numbers it gives
to a function's locals and temporaries, so a function whose code differs from retail only in swapped
operands usually declares its locals differently: one variable shared by two loops, a result declared at
the top, or a local the original had and ours lacks. This tries such changes and links each one.

Usage: python tools/localorder.py [-2 | -r a,b,c] <src.cpp> <companion sources,...|-> <symbol> <VA>
  -r a,b,c  diagnosis only, never for the source: try statements the compiler removes, a = a, then a and b, ... before each
      statement (a, b, c: different members, reachable everywhere in the function).
  -2  also try pairs of changes. The best variants are printed; the source is not changed.
  The best variant's function text is written to build/lo/best.txt.
"""
import os, re, shutil, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cc, pe, ppcmask, xdk
from concurrent.futures import ThreadPoolExecutor
from cmp import retail_len
from findcode import map_functions
from match import ROOT, ORIG, _link

DECL = re.compile(r'^(\t+)((?:const )?(?:unsigned )?(?:int|bool|float|double|char|byte|short|DWORD|long|XUID|'
                  r'size_t|(?:struct )?\w+(?:_t|_s)? ?\*|const char ?\*))\s*(\w+)( = [^;]*)?;$')
LOOP = re.compile(r'for \( (int|unsigned int) (\w+) = ')


def function(text, sym):
    m = re.match(r'\?(\w+)@(?:(\w+)@)?', sym)
    c = re.match(r'\?\?([01])(\w+)@', sym)
    if not m and not c:
        return []
    pat = r'\b%s::%s%s\s*\(' % (c.group(2), '~' if c.group(1) == '1' else '', c.group(2)) if c else \
          (r'\b%s::%s\s*\(' % (m.group(2), m.group(1)) if m.group(2) else r'^[\w \*]*\b%s\s*\(' % m.group(1))
    out = []
    for m in re.finditer(pat, text, re.M):
        i = text.rfind('\n', 0, m.start()) + 1
        if text[i] in ' \t':
            continue
        j = text.find('\n}', i)
        b = text.find('{', i)
        if 0 < b < j and ';' not in text[i:b].split(')')[-1]:
            out.append((i, j + 2))
    return out


def mutations(f):
    """[(name, new text)] of single changes to the function text f."""
    b = f.index('\n', f.index('{')) + 1 if '\n' in f[f.index('{'):] else len(f)
    head, body = f[:b], f[b:]
    lines = body.split('\n')
    out = [('unused int first', head + '\tint unused1;\n' + body),
           ('two unused ints', head + '\tint unused1;\n\tint unused2;\n' + body)]
    decls = [(k, DECL.match(l)) for k, l in enumerate(lines)]
    decls = [(k, m) for k, m in decls if m]
    names = {}
    for k, m in decls:
        names.setdefault((m.group(2), m.group(3)), []).append((k, m))
    for (typ, nm), ks in names.items():
        if 'const ' in typ and '*' not in typ:
            continue
        L = list(lines)
        for k, m in ks:
            L[k] = '%s%s%s;' % (m.group(1), nm, m.group(4)) if m.group(4) else None
        L = [x for x in L if x is not None]
        out.append(('hoist %s' % nm, head + '\t%s %s;\n' % (typ, nm) + '\n'.join(L)))
        if len(ks) > 1:     # share only the later ones with the first
            L = list(lines)
            for k, m in ks[1:]:
                L[k] = '%s%s%s;' % (m.group(1), nm, m.group(4)) if m.group(4) else ''
            out.append(('share %s' % nm, head + '\n'.join(L)))
    loops = LOOP.findall(body)
    for typ, nm in sorted(set(loops)):
        g = body.replace('for ( %s %s = ' % (typ, nm), 'for ( %s = ' % nm)
        out.append(('hoist loop %s' % nm, head + '\t%s %s;\n' % (typ, nm) + g))
    # the reverse: a loop variable declared at the top goes into each loop
    for k, m in decls:
        if m.group(2) in ('int', 'unsigned int') and not m.group(4) and m.group(1) == '\t':
            nm = m.group(3)
            L = lines[:k] + lines[k + 1:]
            g, n = re.subn(r'for \( %s = ' % nm, 'for ( %s %s = ' % (m.group(2), nm), '\n'.join(L))
            if n:
                out.append(('loop %s in each for' % nm, head + g))
                for (t2, n2), ks in names.items():      # with another variable shared at the top
                    if n2 != nm and any(m2.group(4) for _, m2 in ks):
                        G = g.split('\n')
                        for q, l in enumerate(G):
                            d = DECL.match(l)
                            if d and d.group(3) == n2 and d.group(4):
                                G[q] = '%s%s%s;' % (d.group(1), n2, d.group(4))
                        out.append(('loop %s in each for, hoist %s' % (nm, n2), head + '\t%s %s;\n' % (t2, n2) + '\n'.join(G)))
    # neighbouring declarations the other way round
    for (k, m), (k2, m2) in zip(decls, decls[1:]):
        if k2 == k + 1 and not (m2.group(4) and re.search(r'\b%s\b' % m.group(3), m2.group(4))):
            L = list(lines)
            L[k], L[k2] = L[k2], L[k]
            out.append(('swap %s, %s' % (m.group(3), m2.group(3)), head + '\n'.join(L)))
    # declarations at the top moved to the end of the top block, or given to the first use
    for k, m in decls:
        if not m.group(4) and m.group(1) == '\t':
            for k2 in range(k + 1, len(lines)):
                if re.match(r'^\t+%s = [^;]*;$' % m.group(3), lines[k2]):
                    if not any(re.search(r'\b%s\b' % m.group(3), l) for l in lines[k + 1:k2]):
                        L = list(lines)
                        t = re.match(r'^(\t+)(.*)$', L[k2])
                        L[k2] = '%s%s %s' % (t.group(1), m.group(2), t.group(2))
                        del L[k]
                        out.append(('sink %s' % m.group(3), head + '\n'.join(L)))
                    break
    for k, m in decls:
        if m.group(4):
            L = list(lines)
            L.insert(k, m.group(1) + 'int unused1;')
            out.append(('unused before %s' % m.group(3), head + '\n'.join(L)))
    return out


def removed(f, lvalues):
    """Mutations that add statements the compiler removes, lvalue = lvalue, before each statement.

    LTCG numbers the address expressions of a function before it drops dead statements, so code that
    left no instructions behind still decides operand order. Only distinct addresses count."""
    b = f.index('\n', f.index('{')) + 1
    head, lines = f[:b], f[b:].split('\n')
    out, pp = [], 0
    for k, l in enumerate(lines):
        if l.startswith('#'):
            pp += l.startswith('#if') - l.startswith('#endif')
            continue
        prev = next((x for x in reversed(lines[:k]) if x.strip()), '{')
        if pp or not re.match(r'^\t+[A-Za-z*(]', l) or re.match(r'^\t+(else|case|default)\b', l) or \
                not re.search(r'[;{}]\s*(//.*)?$', prev):
            continue
        t = re.match(r'^\t+', l).group(0)
        for n in range(1, len(lvalues) + 1):
            L = lines[:k] + ['%s%s = %s;' % (t, x, x) for x in lvalues[:n]] + lines[k:]
            out.append(('%d before line %d: %s' % (n, k + 1, l.strip()[:50]), head + '\n'.join(L)))
    return out


def main():
    args = [a for a in sys.argv[1:] if a != '-2']
    lvalues = None
    if '-r' in args:
        k = args.index('-r')
        lvalues = args[k + 1].split(',')
        del args[k:k + 2]
    src, keep, sym, va = args[0], args[1].split(',') if args[1] != '-' else [], args[2], int(args[3], 16)
    text = open(src, encoding='latin1', newline='').read()
    crlf = '\r\n' in text
    text = text.replace('\r\n', '\n')
    spans = function(text, sym)
    if not spans:
        sys.exit('function not found')
    i, j = spans[0]
    f = text[i:j]
    var = [('as is', f)] + (removed(f, lvalues) if lvalues else mutations(f))
    if '-2' in sys.argv:
        for n, g in mutations(f):
            var += [(n + ' + ' + n2, h) for n2, h in mutations(g)]
    seen, uniq = set(), []
    for n, g in var:
        if g not in seen:
            seen.add(g)
            uniq.append((n, g))
    out = os.path.join(ROOT, 'build', 'lo')
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    comp = [cc.obj_path(s) for s in keep]
    o = pe.Image(ORIG)
    d0, stem = os.path.dirname(src), os.path.splitext(os.path.basename(src))[0]
    idl = ['/D__IDLIB__'] if os.sep + 'idLib' + os.sep in os.path.abspath(src) else []

    def run(k):
        name, g = uniq[k]
        d = os.path.join(out, str(k))
        os.makedirs(d)
        tmp = os.path.join(d0, 'zz%d_%s.cpp' % (k, stem))
        try:
            open(tmp, 'w', encoding='latin1', newline='').write(text[:i] + g + text[j:])
            obj = os.path.join(d, stem + '.obj')
            xdk.run('cl', cc.FLAGS + idl + ['/Fo' + obj, os.path.abspath(tmp)], cwd=ROOT, timeout=300)
            if not os.path.exists(obj):
                return None, name, k, 'does not compile'
        finally:
            if os.path.exists(tmp):
                os.remove(tmp)
        rsp = os.path.join(d, 'm.rsp')
        open(rsp, 'w').write('\n'.join('"%s"' % os.path.abspath(x) for x in [obj] + comp))
        img, mp = _link('m', d, rsp, [])
        for a, n, s in map_functions(mp, img):
            if s == sym:
                code = img.read(a, n)
                while code.endswith(b'\0\0\0\0'):
                    code = code[:-4]
                rc = o.read(va, retail_len(o, va, len(code)))
                A, B = ppcmask.mask_words(code), ppcmask.mask_words(rc)
                bad = sum(A[q:q + 4] != B[q:q + 4] for q in range(0, max(len(A), len(B)), 4))
                shutil.rmtree(d, ignore_errors=True)
                return bad, name, k, '%d/%d bytes' % (len(code), len(rc))
        return None, name, k, 'not in the link'

    with ThreadPoolExecutor(12) as ex:
        res = list(ex.map(run, range(len(uniq))))
    print('%s: as is %s' % (sym, res[0][0]))
    good = sorted((r for r in res if r[0] is not None), key=lambda r: r[0])
    for r in good[:8]:
        print('  %4d  %-40s %s' % (r[0], r[1], r[3]))
    bad = [r for r in res if r[0] is None]
    if bad:
        print('  %d failed, first: %s (%s)' % (len(bad), bad[0][1], bad[0][3]))
    if good:
        open(os.path.join(out, 'best.txt'), 'w').write(uniq[good[0][2]][1])


if __name__ == '__main__':
    main()
