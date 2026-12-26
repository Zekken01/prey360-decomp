"""What read-only data retail has that ours lacks, and the other way round, from the contents alone.

Usage: python tools/rdiff.py [link base] [-n rows] [-from retail address] [-m least bytes]

Both .rdata sections are aligned word by word (words that are addresses count as equal), so strings, constants and tables that are missing,
extra or in another place show up with the name of the object of ours beside them.
"""
import bisect, collections, os, re, struct, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path.insert(0, 'tools')
import pe

def opt(f, d): return sys.argv[sys.argv.index(f) + 1] if f in sys.argv else d
base = sys.argv[1] if len(sys.argv) > 1 and sys.argv[1][0] != '-' else 'build/snap/all_ref'
R, I = pe.Image('orig/default.pe'), pe.Image(base + '.pe')

def section(im):
    s = [s for s in im.sections if s.name == '.rdata'][0]
    return im.image_base + s.rva, im.read(im.image_base + s.rva, s.vsize)

def words(im, lo, d):
    end = max(im.image_base + s.rva + s.vsize for s in im.sections); w = struct.unpack('>%dI' % (len(d) // 4), d[:len(d) // 4 * 4])
    return ['P' if 0x82000400 <= x < end and x >> 24 in (0x82, 0x83) else x for x in w]

rlo, rd = section(R); ilo, idd = section(I); A, B = words(R, rlo, rd), words(I, ilo, idd)
NAMES = []
for l in open(base + '.map', encoding='latin1'):
    m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(?:[fi]\s+)*(\S+)\s*$', l)
    if m and ilo <= int(m[2], 16) < ilo + len(idd): NAMES.append((int(m[2], 16), m[1], m[3]))
NAMES.sort(); KEYS = [n[0] for n in NAMES]

def name(a):
    i = bisect.bisect_right(KEYS, a) - 1
    return '%s+%x %s' % (NAMES[i][1][:46], a - NAMES[i][0], NAMES[i][2].split(':')[-1][:28]) if i >= 0 else '?'

def grams(W, n):
    c = collections.defaultdict(list)
    for i in range(len(W) - n + 1): c[tuple(W[i:i + n])].append(i)
    return c

def anchors(a0, a1, b0, b1, n):
    ga, gb = grams(A[a0:a1], n), grams(B[b0:b1], n)
    P = sorted((v[0] + a0, gb[k][0] + b0) for k, v in ga.items() if len(v) == 1 and len(gb.get(k, ())) == 1)
    tails, back, at = [], [-1] * len(P), []                    # longest rising run
    for i, (_, y) in enumerate(P):
        j = bisect.bisect_left(tails, y)
        if j == len(tails): tails.append(y); at.append(i)
        else: tails[j] = y; at[j] = i
        back[i] = at[j - 1] if j else -1
    out, i = [], at[-1] if at else -1
    while i >= 0: out.append(P[i]); i = back[i]
    return out[::-1]

def align(a0, a1, b0, b1, n=6):
    """equal stretches (a, b, words)"""
    while a0 < a1 and b0 < b1 and A[a0] == B[b0]: yield a0, b0, 1; a0 += 1; b0 += 1
    if a0 >= a1 or b0 >= b1: return
    P = []
    while n and not P: P = anchors(a0, a1, b0, b1, n); n -= 1 if n <= 3 else 1
    for x, y in P:
        if x < a0 or y < b0: continue
        i, j = x, y
        while i > a0 and j > b0 and A[i - 1] == B[j - 1]: i -= 1; j -= 1
        if n > 0 and i > a0 and j > b0: yield from align(a0, i, b0, j, n)
        while i < a1 and j < b1 and A[i] == B[j]: yield i, j, 1; i += 1; j += 1
        a0, b0 = i, j

def text(d, o, n):
    b = d[o:o + max(n, 4)]; t = re.findall(rb'[\x09\x0a\x20-\x7e]{4,}', b)
    return ' | '.join(repr(x.decode('latin1'))[:60] for x in t[:3]) if t and sum(map(len, t)) > len(b) // 2 else b[:24].hex(' ', 4)

if __name__ == '__main__':
    sys.setrecursionlimit(100000)
    last = (-1, -1); rows = []; same = 0
    for a, b, _ in align(0, len(A), 0, len(B)):
        same += 1
        if a != last[0] + 1 or b != last[1] + 1: rows.append((last[0] + 1, a, last[1] + 1, b))
        last = a, b
    rows.append((last[0] + 1, len(A), last[1] + 1, len(B)))
    lo = int(opt('-from', '0'), 16); least = int(opt('-m', '1')); k = 0
    print('%d of %d words aligned; %d places differ' % (same, len(A), len(rows)))
    for a0, a1, b0, b1 in rows:
        if rlo + 4 * a0 < lo or 4 * max(a1 - a0, b1 - b0) < least: continue
        k += 1
        if k > int(opt('-n', '60')): break
        print('%08x retail %4d ours %4d  now %+5d  %s' % (rlo + 4 * a0, 4 * (a1 - a0), 4 * (b1 - b0), 4 * (b1 - a1), name(ilo + 4 * b0)))
        if a1 > a0: print('      retail: ' + text(rd, 4 * a0, 4 * (a1 - a0)))
        if b1 > b0: print('      ours:   ' + text(idd, 4 * b0, 4 * (b1 - b0)))
