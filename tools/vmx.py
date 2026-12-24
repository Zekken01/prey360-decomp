"""Decode the vector instructions of the 360 (VMX128) and show a piece of code as named values.

dis(word, address) returns the text of a vector instruction or None. As a program it lists a function with every vector register
renamed to the value it holds (t1, t2 ...), in the order retail computes them, which is close to the order of the source.

Usage: python tools/vmx.py <retail va> <instructions> [image, default retail]
"""
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

A = {0x40e: 'lvlx', 0x44e: 'lvrx', 0x60e: 'lvlxl', 0x64e: 'lvrxl', 0x0ce: 'lvx', 0x1ce: 'stvx', 0x18e: 'stvewx', 0x50e: 'stvlx', 0x54e: 'stvrx', 0x00c: 'lvsl', 0x04c: 'lvsr'}
P5 = {0x010: 'vaddfp', 0x050: 'vsubfp', 0x090: 'vmulfp', 0x0d0: 'vmaddfp', 0x110: 'vmaddcfp', 0x150: 'vnmsubfp', 0x190: 'vmsum3fp', 0x1d0: 'vmsum4fp',
      0x200: 'vpkshss', 0x210: 'vand', 0x250: 'vandc', 0x290: 'vnor', 0x2d0: 'vor', 0x310: 'vxor', 0x350: 'vsel', 0x390: 'vslo', 0x3d0: 'vsro'}
P6 = {0x000: 'vcmpeqfp', 0x080: 'vcmpgefp', 0x100: 'vcmpgtfp', 0x180: 'vcmpbfp', 0x200: 'vcmpequw'}
P6U = {0x230: 'vcfpsxws', 0x270: 'vcfpuxws', 0x2b0: 'vcsxwfp', 0x2f0: 'vcuxwfp', 0x330: 'vrfim', 0x370: 'vrfin', 0x3b0: 'vrfip', 0x3f0: 'vrfiz', 0x630: 'vrefp', 0x670: 'vrsqrtefp',
       0x6b0: 'vexptefp', 0x6f0: 'vlogefp', 0x730: 'vspltw', 0x770: 'vspltisw', 0x7f0: 'vupkd3d'}
P6B = {0x050: 'vrlw', 0x0d0: 'vslw', 0x150: 'vsraw', 0x1d0: 'vsrw', 0x280: 'vmaxfp', 0x2c0: 'vminfp', 0x300: 'vmrghw', 0x340: 'vmrglw'}
V4A = {0x00a: 'vaddfp', 0x04a: 'vsubfp', 0x404: 'vand', 0x444: 'vandc', 0x484: 'vor', 0x4c4: 'vxor', 0x504: 'vnor', 0x40a: 'vmaxfp', 0x44a: 'vminfp', 0x08c: 'vmrghw', 0x18c: 'vmrglw'}
V4C = {0x2c6: 'vcmpgtfp', 0x1c6: 'vcmpgefp', 0x0c6: 'vcmpeqfp'}


def dis(w):
    op = w >> 26; d, a, b, c = w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w >> 6 & 31
    D = d | (w & 0xc) << 3; X = a | (w & 0x20) | (w & 0x400) >> 4; B = b | (w & 3) << 5
    ra = 'r%d' % a if a else '0'
    if op == 31 and (w & 0x7ff) in A: return '%s v%d, %s, r%d' % (A[w & 0x7ff], d, ra, b)
    if op == 4:
        k = w & 0x7f3
        n = {0x003: 'lvsl', 0x043: 'lvsr', 0x0c3: 'lvx', 0x1c3: 'stvx', 0x183: 'stvewx', 0x403: 'lvlx', 0x443: 'lvrx', 0x503: 'stvlx', 0x543: 'stvrx', 0x083: 'lvewx'}.get(k)
        if n: return '%s v%d, %s, r%d' % (n, D, ra, b)
        if w & 0x10 and w & 0x7f0 != 0 and (w & 0x210) == 0x210 and False: return None
        if w & 0x7ff in V4A: return '%s v%d, v%d, v%d' % (V4A[w & 0x7ff], d, a, b)
        if w & 0x3ff in V4C: return '%s v%d, v%d, v%d' % (V4C[w & 0x3ff], d, a, b)
        if w & 0x7ff == 0x28c: return 'vspltw v%d, v%d, %d' % (d, b, a)
        if w & 0x7ff == 0x38c: return 'vspltisw v%d, %d' % (d, a - 32 if a > 15 else a)
        if w & 0x7ff in (0x10a, 0x14a): return '%s v%d, v%d' % ('vrefp' if w & 0x7ff == 0x10a else 'vrsqrtefp', d, b)
        n = {46: 'vmaddfp', 47: 'vnmsubfp', 42: 'vsel', 43: 'vperm', 44: 'vsldoi'}.get(w & 63)
        if n == 'vsldoi': return 'vsldoi v%d, v%d, v%d, %d' % (d, a, b, c & 15)
        if n in ('vmaddfp', 'vnmsubfp'): return '%s v%d, v%d, v%d, v%d' % (n, d, a, c, b)
        if n: return '%s v%d, v%d, v%d, v%d' % (n, d, a, b, c)
        if (w & 0x10) == 0x10: return 'vsldoi v%d, v%d, v%d, %d' % (D, X, B, c & 15)
    if op == 5:
        n = P5.get(w & 0x3d0)
        if n in ('vmaddfp', 'vnmsubfp', 'vsel'): return '%s v%d, v%d, v%d, v%d' % (n, D, X, B, D)
        if n: return '%s v%d, v%d, v%d' % (n, D, X, B)
    if op == 6:
        if w & 0x630 == 0x210: return 'vpermwi v%d, v%d, 0x%02x' % (D, B, a | (w >> 1 & 0xe0))
        if w & 0x730 == 0x710: return 'vrlimi v%d, v%d, %d, %d' % (D, B, a, w >> 6 & 3)
        if w & 0x730 == 0x610: return 'vpkd3d v%d, v%d, %d, %d, %d' % (D, B, a >> 2, a & 3, w >> 6 & 3)
        if w & 0x390 in P6: return '%s v%d, v%d, v%d' % (P6[w & 0x390], D, X, B)
        if w & 0x7f0 in P6U:
            n = P6U[w & 0x7f0]
            return '%s v%d, %d' % (n, D, a - 32 if a > 15 else a) if n == 'vspltisw' else '%s v%d, v%d' % (n, D, B) + (', %d' % a if n in ('vspltw', 'vupkd3d', 'vcfpsxws', 'vcfpuxws', 'vcsxwfp', 'vcuxwfp') else '')
        if w & 0x3d0 in P6B: return '%s v%d, v%d, v%d' % (P6B[w & 0x3d0], D, X, B)


def main():
    import pe
    from cmp import dis as scalar
    from match import ORIG
    I = pe.Image(sys.argv[3] if len(sys.argv) > 3 else ORIG); at = int(sys.argv[1], 16); name = {}; k = 0
    for i in range(int(sys.argv[2])):
        b = I.read(at + 4 * i, 4); t = dis(int.from_bytes(b, 'big'))
        if not t:
            t = scalar(b, at + 4 * i); t = ' '.join(t) if isinstance(t, list) else t
            print('%03x        %s' % (4 * i, t)); continue
        m, r = t.split(' ', 1); p = r.split(', '); store = m.startswith('st')
        if m in ('vmr',) or (m == 'vor' and len(p) == 3 and p[1] == p[2]): name[p[0]] = name.get(p[1], p[1]); print('%03x        copy %s' % (4 * i, name[p[0]])); continue
        q = [name.get(x, x) if x.startswith('v') else x for x in p]
        if store: print('%03x        %s %s' % (4 * i, m, ', '.join(q))); continue
        k += 1; name[p[0]] = 't%d' % k; print('%03x  %-4s = %s( %s )' % (4 * i, 't%d' % k, m, ', '.join(q[1:])))


if __name__ == '__main__':
    main()
