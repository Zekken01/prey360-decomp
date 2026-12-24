"""Open functions whose stack frame has another size than in retail: a buffer has a wrong size or a variable is shared differently."""
import sys,re; sys.path.insert(0,'tools')
from variants import *
I=pv.pe.Image('build/snap/all_ref.pe'); F={s:(a,z) for a,z,s in pv.map_functions(open('build/snap/all_ref.map',encoding='latin1').read(),I)}
def info(L):
    f=0; objs=set(); sv=None
    for x in L[:40]:
        m=re.match(r'stwu r1, -(0x[0-9a-f]+|\d+)\(r1\)',x)
        if m: f=int(m[1],0); break
    for x in L:
        m=re.match(r'addi r\d+, r1, (0x[0-9a-f]+|\d+)$',x)
        if m: objs.add(int(m[1],0))
    return f,len(objs)
for l in open('config/open.txt'):
    q=l.split(); s=q[-1]
    if s not in F: continue
    a=info(code(I,*F[s])); b=info(code(pv.R,int(q[2],16),int(q[3].split('/')[1])*4))
    if a[0]!=b[0]: print('%s %s frame %x / %x (%+d)  stack addresses %d / %d  %s'%(q[0],q[1],a[0],b[0],a[0]-b[0],a[1],b[1],s[:90]))
