"""Parameters that every caller passes as the same constant.

The linker propagates such a constant into the function and drops the code that depends on it, but the dropped code has already
been counted: it changes the order of operands and registers. An open function with such a parameter may lack a branch in our
source (CVenomPakEntry::SetPath and SetName became equal that way).

Usage: python tools/constargs.py [symbol text ...]     without a text: all functions of config/open.txt
"""
import re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

args = sys.argv[1:]
rows = [l.split() for l in open('config/open.txt') if len(l.split()) > 4]


def one(q):
    r = subprocess.run([sys.executable, 'tools/callargs.py', q[2]], capture_output=True, text=True)
    calls = [l for l in r.stdout.split('\n') if ' | ' in l]
    if not calls: return q, 0, {}
    regs = {}
    for l in calls:
        for part in l.split('|'):
            m = re.search(r'\bli (r\d+), (\S+)', part); x = re.search(r'\b(r\d+)\b', part)
            if m: regs.setdefault(m[1], []).append(m[2])
    return q, len(calls), {k: v[0] for k, v in regs.items() if len(v) == len(calls) and len(set(v)) == 1 and k in ('r3', 'r4', 'r5', 'r6', 'r7', 'r8', 'r9', 'r10')}


rows = [q for q in rows if not args or any(a in q[-1] for a in args)]
with ThreadPoolExecutor(8) as ex:
    for q, n, c in ex.map(one, rows):
        if c: print('%4s %4s %s %2d callers  %-34s %s' % (q[0], q[1], q[2], n, ' '.join('%s=%s' % x for x in sorted(c.items())), q[-1][:100]))
