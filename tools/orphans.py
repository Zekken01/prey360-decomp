"""List retail functions that nothing in the image reaches: no direct call or branch and no address in a table or in code.

With /Gy- the linker keeps such a function although all its callers inlined it, so each one shows a helper of the
original source. Use the helper in its callers: a value that passes through its parameters gets another register.

Usage: python tools/orphans.py <first va> <last va> [-a]     (-a: also those that our source already has)
"""
import os, struct, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import pe


def main():
    a = [x for x in sys.argv[1:] if x != '-a']; everything = '-a' in sys.argv
    lo, hi = int(a[0], 16), int(a[1], 16)
    image = pe.Image(os.path.join(ROOT, 'orig', 'default.pe')); used = set()
    for s in image.sections:
        base = image.image_base + s.rva; n = s.vsize & ~3
        data = image.read(base, n); words = struct.unpack('>%dI' % (len(data) // 4), data[:len(data) // 4 * 4])
        if s.name != '.text':
            if s.name != '.pdata':
                used.update(w for w in words if lo <= w <= hi)
            continue
        high = {}
        for i, w in enumerate(words):
            op = w >> 26; va = base + 4 * i
            if op == 18 and not w & 2:                          # b, bl
                d = w & 0x3fffffc; used.add(va + d - (0x4000000 if d & 0x2000000 else 0))
            elif op == 16 and not w & 2:                        # bc
                d = w & 0xfffc; used.add(va + d - (0x10000 if d & 0x8000 else 0))
            elif op == 15 and not (w >> 16) & 31:               # lis
                high[(w >> 21) & 31] = (w & 0xffff) << 16
            elif op == 14 and (w >> 16) & 31 in high:           # addi: the address of a function
                used.add((high[(w >> 16) & 31] + ((w & 0xffff) ^ 0x8000) - 0x8000) & 0xffffffff)
    for l in open(os.path.join(ROOT, 'config', 'coverage_all.txt')):
        q = l.split(None, 3); va = int(q[0], 16)
        if lo <= va <= hi and va not in used and (everything or q[2] in ('UNKNOWN', 'PAIRED')):
            print(q[0], q[1], q[2], q[3].strip())


if __name__ == '__main__':
    main()
