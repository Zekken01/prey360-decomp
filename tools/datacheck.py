"""Compare the contents of the initialised data with retail's, word by word, once the variables stand at retail's addresses.

tools/datashift.py checks where the variables are, this checks what they hold: default values and ranges of cvars, float constants, tables,
and constants from headers that a file includes in another order. Pointers into .data must be the same number; pointers to strings are
compared by the text; pointers to functions are not compared (small functions with equal code get each other's names).

Usage: python tools/datacheck.py [link base]
"""
import bisect, os, re, struct, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path.insert(0, 'tools')
import pe

START, END = 0x82989000, 0x829CBDF0     # behind the C runtime's tables, up to the import addresses


def main():
    base = sys.argv[1] if len(sys.argv) > 1 else 'build/snap/all_ref'
    R, I = pe.Image('orig/default.pe'), pe.Image(base + '.pe'); n = (END - START) // 4
    A, B = (struct.unpack('>%dI' % n, im.read(START, 4 * n)) for im in (R, I))
    span = lambda s: (I.image_base + s.rva, I.image_base + s.rva + s.vsize)
    ro, text = span(I.section('.rdata')[0]), span(I.section('.text')[0])
    Y = sorted((int(m[2], 16), m[1], m[3].split()[-1]) for m in re.finditer(r'^ [0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(\S.*)$',
               open(base + '.map', encoding='latin1').read(), re.M)); K = [y[0] for y in Y]
    string = lambda im, a: im.read(a, 64).split(b'\0')[0]
    count = 0
    for i, (x, y) in enumerate(zip(A, B)):
        if x == y or text[0] <= x < text[1] and text[0] <= y < text[1]: continue
        if ro[0] <= x < ro[1] and ro[0] <= y < ro[1]:
            p, q = string(R, x), string(I, y)
            if p == q or b'\x82' in (p[:1], q[:1]): continue        # a table of addresses, not a text
            v = '%r | %r' % (p, q)
        else: v = '%08x | %08x' % (x, y)
        a = START + 4 * i; k = bisect.bisect_right(K, a) - 1; count += 1
        print('%08x retail | ours: %s  %s+%x %s' % (a, v, Y[k][1][:60], a - Y[k][0], Y[k][2]))
    print('%d words, %d differ' % (n, count))


if __name__ == '__main__': main()
