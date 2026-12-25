# depths.py [link base] [file.cpp ...]: cuts retail's order of each file into passes, does the same with our link, and prints the
# functions that stand in another pass. The passes come from the place of the definitions (falling within a pass) and the depth
# our source gives; what the model gets wrong is wrong on both sides and drops out. Fix the shallowest first: a wrong depth in a
# small helper moves all its callers.
import sys,os,collections; sys.path.insert(0,'tools')
from sourceplace import *
a=[x for x in sys.argv[1:] if x[0]!='-']; base='build/snap/all_ref'
if a and os.path.exists(a[0]+'.map'): base=a.pop(0)
P,Q=passes(order()); R=retail(); O=collections.defaultdict(list); st=collections.defaultdict(list)
for k in W:
    if ':' in k: st[k.split(':',1)[1]].append(k)
for l in open(base+'.map',encoding='latin1'):
    q=l.split()
    if len(q)>=5 and q[3]=='f' and ':' in q[0]:
        s=q[1]; k=s if s in W else (st[s][0] if len(st.get(s,()))==1 else None)
        if k and not W[k][2]: O[W[k][0]].append((int(q[2],16),k))
O={f:[k for _,k in sorted(set(v))] for f,v in O.items()}
def cut(r):
    n=len(r); X=[W[k][1] for k in r]; q=[Q[k] for k in r]
    if not n: return {}
    M=max(q)+2; INF=1e9; best=[[INF]*(M+1) for _ in range(n)]; back=[[0]*(M+1) for _ in range(n)]
    for i in range(n):
        for p in range(1,M+1):
            c=0 if q[i]==p else 1
            if i==0: best[i][p]=c; continue
            for z in range(1,p+1):
                w=best[i-1][z]+(1.5 if z==p and X[i]>X[i-1] else 0)
                if w+c<best[i][p]: best[i][p]=w+c; back[i][p]=z
    p=min(range(1,M+1),key=lambda p:best[n-1][p]); ps=[0]*n
    for i in range(n-1,-1,-1): ps[i]=p; p=back[i][p]
    return dict(zip(r,ps))
if __name__=='__main__':
    out=[]
    for f in files:
        if a and f not in a or f not in R: continue
        r=[k for k in dict.fromkeys(R[f])]; o=[k for k in dict.fromkeys(O.get(f,[]))]; both=set(r)&set(o)
        A,B=cut([k for k in r if k in both]),cut([k for k in o if k in both])
        for k in A:
            if A[k]!=B[k]: out.append((min(A[k],B[k]),files.index(f),f,k,A[k],B[k]))
    out.sort(); print(len(out),'functions stand in another pass')
    for m,_,f,k,p,q in out:
        w=max(need[k],key=lambda x:P[x],default=None)
        print('retail %2d ours %2d (source %2d) %-32s %-66s %s'%(p,q,Q[k],f[4:][-32:],(k.split(':',1)[-1] if ':' in k else k)[:66],w[:40] if w else ''))
