"""Prints the strings of a stretch of retail's read-only data (or of a link: -i base).

Usage: python tools/rstr.py <from> <to> [-i link base]
"""
import os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT); sys.path.insert(0, 'tools')
import pe
im = pe.Image(sys.argv[sys.argv.index('-i') + 1] + '.pe' if '-i' in sys.argv else 'orig/default.pe')
a, b = int(sys.argv[1], 16), int(sys.argv[2], 16); d = im.read(a, b - a); i = 0
while i < len(d):
    e = d.find(b'\0', i); e = len(d) if e < 0 else e; s = d[i:e]
    if s and all(31 < c < 127 or c in (9, 10, 13) for c in s): print('%08x %r' % (a + i, s.decode('latin1')[:110])); i = (e + 4) & ~3
    else:
        if d[i:i + 4] != b'\0\0\0\0': print('%08x %s' % (a + i, d[i:i + 4].hex()))
        i += 4
