"""How many more locals would make a function equal? Diagnosis only: the filler is never written to the source.

The code generator numbers variables; the number modulo 32 decides the order of commutative operands and some registers. A function
that becomes equal with n extra variables has n (or n + 32) variables more in retail's source, or its inlined functions have.

Usage: python tools/padscan.py [symbol text ...] [-s most seconds of its small link, default 3] [-j jobs]
"""
import os, re, sys
sys.path.insert(0, 'tools')
from variants import *
import hoist


def main():
    av = sys.argv[1:]; opt = lambda k, d: av[av.index(k) + 1] if k in av else d
    most = float(opt('-s', '3')); jobs = int(opt('-j', '8')); names = [a for i, a in enumerate(av) if not a.startswith('-') and (i == 0 or av[i - 1] not in ('-s', '-j'))]
    for g in ('idlib', 'game', 'engine'): hoist.FILES.extend(l.strip().replace('\\', '/') for l in open('config/files_%s.txt' % g) if l.strip() and 'xdksamples' not in l)
    still = {l.split()[-1] for l in open('config/open.txt')}
    for l in open('config/context.txt'):
        q = l.split(); s = q[0]
        if s not in still or float(q[2]) > most or (names and not any(n in s for n in names)): continue
        for f, body, h in hoist.find(s):
            first = re.search(r'\(([^()]*)\)', body[:h]); args = [a.strip().split()[-1].strip('*&') for a in (first[1].split(',') if first else []) if len(a.split()) > 1 and '=' not in a]
            src_ = '(size_t)this' if '::' in body[:h].split('(')[0] and 'static' not in body[:60] else '(size_t)&%s' % args[0] if args else '(size_t)&idMath::M_MS2SEC'
            V = [('0', [])] + [(str(n), [(body, body[:h] + ''.join('\tint pad%d = (int)%s + %d;\n' % (k, src_, k) for k in range(n)) + body[h:])]) for n in range(1, 32)]
            r = quick(s, V, jobs=jobs, quiet=True); score = {}
            for n, x in r: score.setdefault(x.split('(')[0], []).append(n)
            order = sorted(score, key=lambda x: sum(int(y) * w for y, w in zip(re.findall(r'\d+', x), (4, 1, 1))) if x[:1].isdigit() else 9999)
            print('%-66s now %s; best: %s' % (s[:66], r[0][1].split('(')[0], ' | '.join('%s with %s' % (x[:24], ','.join(score[x][:12])) for x in order[:3])), flush=True); break


if __name__ == '__main__':
    main()
