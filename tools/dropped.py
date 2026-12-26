"""Functions that stand in retail but that our retail-like link drops because nothing calls them.

Usage: python tools/dropped.py [link base]

The linker keeps an ordinary function if something calls it, even if every call is inlined. So each row is a call that retail's source has
and ours lacks: the code is written out by hand somewhere, or the call is missing.
"""
import re, sys
b = sys.argv[1] if len(sys.argv) > 1 else 'build/snap/all_ref'
M = set(re.findall(r'(?m)^\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+[0-9a-f]{8}\s+f\s', open(b + '.map', encoding='latin1').read())); n = t = 0
for l in open('config/coverage_all.txt'):
    q = l.split(None, 3)
    if q[2] == 'LIB' or len(q) < 4 or '(a copy)' in q[3] or '(same code)' in q[3] or '__catch$' in q[3] or '__unwind$' in q[3]: continue
    s = [x for x in q[3].split() if x[0] in '?_']
    if s and not any(x.split(':')[-1] in M for x in s): n += 1; t += int(q[1]); print(q[0], '%6s' % q[1], s[0][:110])
print(n, 'functions,', t, 'bytes')
