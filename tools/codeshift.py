# codeshift.py [link base] [-n bytes]: walks our code section and retail's side by side. Every place where the distance between
# a function and its retail partner changes is a place where one side has more code; the functions of ours in the gap are listed.
import sys; sys.path.insert(0,'tools')
import pe
from findcode import map_functions
a=[x for x in sys.argv[1:] if not x.startswith('-')]; b=a[0] if a else 'build/snap/all_ref'
N=int(sys.argv[sys.argv.index('-n')+1],0) if '-n' in sys.argv else 1
if '-n' in sys.argv and a and a[-1]==sys.argv[sys.argv.index('-n')+1]: b=a[0] if len(a)>1 else 'build/snap/all_ref'
I=pe.Image(b+'.pe'); t=open(b+'.map',encoding='latin1').read()
F=sorted(set((x,n,s) for x,n,s in map_functions(t,I)))
at={}
for l in t.splitlines():
    q=l.split()
    if len(q)>=3 and ':' in q[0] and len(q[2])==8:
        try: at.setdefault(q[1],int(q[2],16))
        except ValueError: pass
R=[]
for l in open('config/coverage_all.txt'):
    q=l.split(None,3)
    if len(q)<4 or q[2]=='LIB': continue
    for s in q[3].split():
        if s in at: R.append((int(q[0],16),int(q[1]),at[s],s)); break
for l in open('config/open.txt'):
    pass
R.sort()
# keep the longest chain in which both addresses rise
import bisect
tail=[]; idx=[]; prev=[-1]*len(R)
for i,r in enumerate(R):
    k=bisect.bisect_left(tail,r[2])
    if k==len(tail): tail.append(r[2]); idx.append(i)
    else: tail[k]=r[2]; idx[k]=i
    prev[i]=idx[k-1] if k else -1
c=[]; i=idx[-1]
while i>=0: c.append(R[i]); i=prev[i]
c.reverse(); print(len(R),'pairs',len(c),'in order')
A=[f[0] for f in F]; plus=minus=0
for p,q in zip(c,c[1:]):
    d=(q[2]-q[0])-(p[2]-p[0])
    if d>0: plus+=d
    else: minus-=d
    if abs(d)>=N:
        i=bisect.bisect_right(A,p[2]); j=bisect.bisect_left(A,q[2])
        print('%08x %+6d after %-60s ours between: %s'%(q[0],d,p[3][:60],' '.join('%s(%d)'%(f[2][:60],f[1]) for f in F[i:j])[:400]))
print('ours has %d more in some places, %d less in others'%(plus,minus))
