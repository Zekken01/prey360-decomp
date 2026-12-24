"""Search for the order of independent statements: moves statements of a block around and keeps what comes closer to retail.

For code that fills structures or clears members, where the scheduler mixes the stores and the source order cannot be read off.
Needs a small link (config/context.txt, see tools/context.py). The statements must not depend on each other; blocks in braces
move as a whole. Prints the best order; no source file is changed. Every order it finds is only a candidate: check it with a full build.

Usage: python tools/orderclimb.py <symbol text> '<first statement>' '<text behind the last statement>' [-s seconds, default 60] [-j jobs]
                                  [-keep 'a|b' (texts of statements that keep their relative order)] [-seed n]
"""
import random, sys, time
sys.path.insert(0, 'tools')
from variants import *
import context


def units(text):
    out = []; depth = 0; cur = ''
    for l in text.split('\n')[:-1]:
        cur += l + '\n'; depth += l.count('{') - l.count('}')
        if depth == 0 and l.strip() and (l.rstrip().endswith((';', '}')) or '//' in l): out.append(cur); cur = ''
    if cur: out.append(cur)
    return out


def masked(I, a, n):
    """instructions without the parts that depend on where things are linked"""
    return [re.sub(r'(lis r\d+, ).*|((?:addi|lfs|lwz) [rf]\d+, (?:r\d+, )?)-?0x[0-9a-f]{4,}.*|(bl ).*', lambda m: m[1] or m[2] or m[3], x) for x in code(I, a, n)]


def main():
    av = sys.argv[1:]; opt = lambda k, d: av[av.index(k) + 1] if k in av else d
    q = next(l.split(None, 3) for l in open('config/context.txt') if av[0] in l.split()[0]); sym, f, name = q[0], q[1], q[3].strip()
    row = next(l.split() for l in open('config/open.txt') if l.split()[-1] == sym); va = row[2]
    t = src(f); i = t.index(av[1]); i = t.rfind('\n', 0, i) + 1; j = t.index(av[2], i); j = t.rfind('\n', 0, j) + 1; old = t[i:j]; S = units(old)
    assert ''.join(S) == old and t.count(old) == 1
    keep = [k for k in opt('-keep', '').split('|') if k]; random.seed(int(opt('-seed', '1')))
    B = masked(pv.R, int(va, 16), 4 * int(row[3].split('/')[1]))

    def score(I, fs, s, w, show, out):
        if s not in fs: return '9999'
        m = difflib.SequenceMatcher(None, masked(I, *fs[s]), B, False); return '%d' % (len(B) - sum(x.size for x in m.get_matching_blocks()))
    pv.diff = score; pv.REF = False; jobs = int(opt('-j', '9')); comp = ','.join(context.members(f, name, sym))
    legal = lambda o: [next((k for k in keep if k in u), None) for u in o if any(k in u for k in keep)] == [next(k for k in keep if k in u) for u in S if any(k in u for k in keep)]
    ev = lambda L: [int(x) if x.isdigit() else 9999 for _, x in pv.run([f], comp, [(sym, va)], [('v%d' % k, [(old, ''.join(o))]) for k, o in enumerate(L)], jobs=jobs, export=True, quiet=True)]
    t0 = time.time(); limit = float(opt('-s', '60')); best = [(ev([S])[0], S)]; print('now', best[0][0], '(%d statements)' % len(S), flush=True)
    while time.time() - t0 < limit and best[0][0]:
        new = []
        while len(new) < 4 * jobs:
            o = list(random.choice(best)[1])
            for _ in range(random.choice((1, 1, 2, 3))):
                k = random.randrange(len(o)); n = random.choice((1, 1, 2, 3)); c = o[k:k + n]; del o[k:k + n]; p = random.randrange(len(o) + 1); o[p:p] = c
            if legal(o): new.append(o)
        pool = sorted(best + list(zip(ev(new), new)), key=lambda z: z[0]); nb = []; seen = set()
        for x in pool:
            y = ''.join(x[1])
            if y not in seen: seen.add(y); nb.append(x)
            if len(nb) == 6: break
        if nb[0][0] < best[0][0]: print('%4.0fs %d' % (time.time() - t0, nb[0][0]), flush=True)
        best = nb
    print('best', best[0][0]); print(''.join(best[0][1]))


if __name__ == '__main__':
    main()
