"""Align the float and double constants of our retail-like link with retail's.

The linker lays the pooled constants (__real@...) out in one run, in the order the program first uses them. A constant that only
one side has is a wrong number in our source or a statement that is missing or too much; it also moves all constants behind it,
which decides which of them can share a base register.

Usage: python tools/constpool.py
"""
import difflib, re, struct, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe
from match import ORIG

LINK = 'build/snap/all_ref'


def main():
    W = pe.Image(LINK + '.pe'); R = pe.Image(ORIG); text = open(LINK + '.map', encoding='latin1').read()
    L = sorted((int(q[2], 16), q[1]) for q in (l.split() for l in text.split('\n')) if len(q) > 2 and q[1].startswith('__real@') and re.match(r'[0-9a-f]{8}$', q[2]))
    own = {}
    for l in open('config/dataname_all.txt'):
        q = l.split()
        if q[2].startswith('__real@') and int(q[1]) > 1: own.setdefault(q[2], int(q[0], 16))
    lo = own[L[0][1]] if L[0][1] in own else min(a for n, a in own.items() if a > 0x820c0000)
    A = []
    for a, n in L: A += [(n[7:], a)]
    end = max(own[n] for _, n in L[-40:] if n in own) + 16; B = []; t = lo; widths = {n[7:]: len(n) - 7 for _, n in L}
    while t < end:      # a word pair is a double if one of ours has that value, else a float
        w = R.read(t, 8).hex()
        if t % 8 == 0 and w in widths: B.append((w, t)); t += 8
        else: B.append((w[:8], t)); t += 4
    val = lambda x: struct.unpack('>f' if len(x) == 8 else '>d', bytes.fromhex(x))[0]
    for op, i, j, p, q in difflib.SequenceMatcher(None, [x[0] for x in A], [x[0] for x in B], False).get_opcodes():
        if op == 'equal': continue
        print('after %s' % (val(A[i - 1][0]) if i else '-'))
        if j > i: print('   ours  ', ' '.join('%.7g@%x' % (val(x), a) for x, a in A[i:j]))
        if q > p: print('   retail', ' '.join('%.7g@%x' % (val(x), a) for x, a in B[p:q]))
    print(len(A), 'constants, retail', len(B))


if __name__ == '__main__':
    main()
