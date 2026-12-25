"""Toggle v.x <-> v[0] inside the header functions that an open function inlines, and report what comes closer to retail.

A header function is part of every function that inlines it, so a right change improves several open functions and
breaks none. Use this to find candidates for one function; then judge a candidate with a full build.
The objects of the small link are all recompiled for every variant (the linker takes an inline function from the first
object that has it).

Usage: python tools/headerforms.py <text in the symbol> [-j jobs] [-f text (only header functions whose head contains it)]
"""
import re, sys, time
sys.path.insert(0, 'tools')
from variants import *
import callforms, context

HEADERS = ['src/idLib/math/%s.h' % n for n in ('Vector', 'Plane', 'Pluecker', 'Matrix', 'Rotation', 'Angles', 'Quat')] + \
          ['src/idLib/bv/%s.h' % n for n in ('Bounds', 'Box', 'Sphere', 'Frustum')] + \
          ['src/idLib/geometry/%s.h' % n for n in ('DrawVert', 'JointTransform', 'Winding', 'Winding2D')]
IX = re.compile(r'(?<=[\w\])])\.([xyz])\b(?!\s*[\[(])')
NX = re.compile(r'(?<=[\w\])])\[ ?([012]) ?\](?!\s*[\[(.])')


def functions(text):
    """(head, start, end) of every inline function"""
    for m in re.finditer(r'(?m)^ID_INLINE [^\n;]*\{[ \t]*$', text):
        yield m[0], m.end(), text.index('\n}', m.end()) + 1


def active(part):
    """offsets of the text that the Xenon build compiles"""
    keep, stack, pos = [], [], 0
    for line in part.split('\n'):
        s = line.strip()
        if s.startswith('#if'): stack.append('XENON' not in s or ('ifdef' in s or 'if defined' in s) and 'ndef' not in s)
        elif s.startswith('#else') and stack: stack[-1] = not stack[-1]
        elif s.startswith('#endif') and stack: stack.pop()
        elif all(stack): keep.append((pos, pos + len(line)))
        pos += len(line) + 1
    return keep


def used(head, body):
    """may the function inline this one? Its name occurs, or it is an operator."""
    n = re.search(r'(?:::|\s)(operator\s*\S+?|\w+)\(', head)
    if not n: return False
    n = n[1]; k = re.search(r'(\w+)::', head); k = k[1] if k else ''
    hint = {'idVec2': 'Vec2', 'idMat3': r'[aA]xis|[mM]at\w*', 'idPlane': r'[pP]lane', 'idBounds': r'[bB]ounds', 'idAngles': r'[aA]ngles', 'idPluecker': r'pl\d?\b|Pluecker|pl\.',
            'idRotation': r'[rR]otat', 'idBox': 'Box|box', 'idFrustum': 'rustum', 'idWinding': 'inding|Point', 'idVec3': '', 'idDrawVert': 'vert|Vert', '': ''}.get(k, r'\b%s\b' % k)
    if hint and not re.search(hint, body): return False
    return n.startswith('operator') or re.search(r'\b%s\(' % n, body) is not None


def candidates(body, only=''):
    for h in HEADERS:
        if not os.path.exists(h): continue
        t = src(h)
        for head, a, z in functions(t):
            if only not in head or not used(head, body): continue
            part = t[a:z]; on = active(part); S = []
            for rx, new in ((IX, lambda m: '[%d]' % 'xyz'.index(m[1])), (NX, lambda m: '.' + 'xyz'[int(m[1])])):
                S += [(m.start(), m.end(), new(m)) for m in rx.finditer(part) if any(p <= m.start() < q for p, q in on)]
            name = re.sub(r'^ID_INLINE |\{|\s+$', '', head).strip()[:60]
            sets = [[s] for s in S] + ([[s for s in S if s[2][0] == k] for k in '[.'] if len(S) > 1 else [])
            for g in sets:
                if g: yield '%s  %s' % (name, ' '.join(part[max(0, s[0] - 8):s[1]].split()[-1] for s in g[:4]) + (' ...' if len(g) > 4 else '')), h, (head + part, head + callforms.apply(part, g))


def main():
    a = sys.argv[1:]; opt = lambda k, d: a[a.index(k) + 1] if k in a else d
    row = next(l.split() for l in open('config/context.txt') if a[0] in l.split()[0])
    body = callforms.body(row[1], row[0]); C = list(candidates(body, opt('-f', '')))
    pv.HJOBS = 3; seen = {}; t0 = time.time()
    V = [('base', {C[0][1]: [(C[0][2][0], C[0][2][0] + ' ')]})]
    for k, (n, h, e) in enumerate(C):
        if src(h).count(e[0]) == 1: V.append(('%d %s' % (k, n), {h: [e]}))
    print('%s: %d variants' % (row[0][:80], len(V)), flush=True)
    R = quick(row[0], V, int(opt('-j', '6')), quiet=True); base = callforms.value(R[0][1])
    print('base %s, %d s, %d variants change something' % (R[0][1], time.time() - t0, sum(x[1] != R[0][1] for x in R)))
    for n, r in sorted((x[:2] for x in R if callforms.value(x[1]) < base), key=lambda x: callforms.value(x[1]))[:30]: print('  ', r, n)


if __name__ == '__main__':
    main()
