"""Compare the order of the object files in our retail-like link with retail, by the addresses of the equal functions.

Usage: python tools/objorder.py    Prints the objects that stand elsewhere in retail; set them in LINK_AS of tools/match.py.
Objects with parts in a second code region can be reported wrongly.
"""
import sys,collections; sys.path.insert(0,'tools'); sys.path.insert(0,'build')
import pe
from findcode import map_functions
b='build/snap/all_ref'; I=pe.Image(b+'.pe'); t=open(b+'.map',encoding='latin1').read()
va={}
for l in open('config/coverage_all.txt'):
    q=l.split(None,3)
    if len(q)>3 and q[2]=='OURS' and '(a copy)' not in q[3]: va.setdefault(q[3].strip(),int(q[0],16))
O=collections.OrderedDict()
for l in t.split('\n'):
    p=l.split()
    if len(p)>=4 and not p[1].startswith(('??__E','??__F')) and p[-1].endswith('.obj') and p[1] in va and 'f' in p[3:-1] and 'i' not in p[3:-1]: O.setdefault(p[-1],[]).append((int(p[2],16),va[p[1]]))
R=[]
for o,L in O.items():
    if len(L)>=3: R.append((sorted(a for a,_ in L)[len(L)//2],sorted(v for _,v in L)[len(L)//2],o,len(L)))
R.sort(); ours=[o for _,_,o,_ in R]; ret=[o for _,o in sorted((v,o) for _,v,o,_ in R)]
print(len(ours),'objects; same position:',sum(a==b for a,b in zip(ours,ret)))
# longest increasing run: objects that would have to move
import bisect
pos={o:i for i,o in enumerate(ret)}; seq=[pos[o] for o in ours]; tails=[]
for x in seq:
    k=bisect.bisect_left(tails,x)
    if k==len(tails): tails.append(x)
    else: tails[k]=x
print('already in order:',len(tails),'to move:',len(seq)-len(tails))
bad=[(a,b) for a,b in zip(ours,ours[1:]) if pos[b]<pos[a]]; print(len(bad),'breaks:',bad[:30])
i=[k for k,o in enumerate(ret)]
for a,b in zip(ours,ours[1:]): pass
mv=[]; best=set()
# members of one longest increasing run
L=[];P=[None]*len(seq);T=[]
for n,x in enumerate(seq):
    k=bisect.bisect_left([seq[t] for t in T],x)
    P[n]=T[k-1] if k else None
    if k==len(T): T.append(n)
    else: T[k]=n
n=T[-1]
while n is not None: best.add(n); n=P[n]
for n,o in enumerate(ours):
    if n not in best: p=pos[o]; print('move %-26s from after %-24s to between %s and %s'%(o,ours[n-1] if n else '-',ret[p-1] if p else '-',ret[p+1] if p+1<len(ret) else '-'))
print('RETAIL image order (ui, sys, renderer, framework):'); k=ret.index('AAS_debug.obj'); print(' '.join(x[:-4] for x in ret[k-2:]))
print('OURS:'); k=ours.index('AAS_debug.obj'); print(' '.join(x[:-4] for x in ours[k-2:]))
