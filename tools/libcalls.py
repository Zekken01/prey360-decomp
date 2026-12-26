"""Calls from our functions into the XDK's libraries that go to another library object than in retail.

Usage: python tools/libcalls.py [link base]

Address masking hides the callee, so a function that calls GetLocalTime looks the same as one that calls GetSystemTime. Compared are the
functions with the same length and the same instructions apart from addresses; the library object of each callee comes from
config/coverage_all.txt (retail) and from the map (ours).
"""
import bisect, re, sys
sys.path.insert(0, 'tools')
import pe
b = sys.argv[1] if len(sys.argv) > 1 else 'build/snap/all_ref'
R, O = pe.Image('orig/default.pe'), pe.Image(b + '.pe')
C = []
for l in open('config/coverage_all.txt'):
    q = l.split(None, 3)
    if len(q) == 4: C.append((int(q[0], 16), int(q[1]), q[2], q[3].strip()))
C.sort(); CA = [c[0] for c in C]; M = {}; at = {}
for l in open(b + '.map', encoding='latin1'):
    m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+f\s+(?:i\s+)?(\S+)\s*$', l)
    if m: M.setdefault(m[1], int(m[2], 16)); at.setdefault(int(m[2], 16), (m[1], m[3]))
def target(w, a):
    d = w & 0x3fffffc; return a + d - ((d & 0x2000000) << 1)
n = bad = 0; P = {}
for va, size, kind, names in C:
    if kind == 'LIB': continue
    s = next((x.split(':')[-1] for x in names.split() if x.split(':')[-1] in M), None)
    if not s: continue
    A = R.read(va, size); B = O.read(M[s], size); L = []
    for i in range(0, size - 3, 4):
        x, y = int.from_bytes(A[i:i + 4], 'big'), int.from_bytes(B[i:i + 4], 'big')
        if x >> 26 != y >> 26: break
        if x >> 26 == 18: L.append((va + i, target(x, va + i), target(y, M[s] + i)))
    else:
        n += 1
        for a, t, u in L:
            k = bisect.bisect(CA, t) - 1; r = C[k] if k >= 0 and t < C[k][0] + C[k][1] else None; o = at.get(u)
            x = re.sub(r'\.lib:', ':', r[3].split()[0]).lower() if r and r[2] == 'LIB' else None; y = o and o[1].lower()
            if not x and not (y and ':' in y) or x and x.endswith('?') or x and not y: continue    # no library on either side, or no name there
            if x and x.split(':')[-1] == y.split(':')[-1]: continue
            bad += 1; P.setdefault((x or r and r[3][:40] or '%08x' % t, y, o[0]), []).append('%08x %s' % (a, s[:70]))
for (x, y, f), L in sorted(P.items(), key=lambda p: len(p[1])):
    print('%4d x retail %-34s ours %-34s %s' % (len(L), x, y, f[:60])); print('\n'.join('         ' + z for z in L[:4 if len(L) < 60 else 0]))
print(n, 'functions compared,', bad, 'calls differ')
