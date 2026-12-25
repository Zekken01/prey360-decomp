# moves.py [link base]: functions of ours that stand at another place of the code section than in retail. The two function
# tables are aligned by length alone, so names play no part in the comparison.
import sys,difflib,collections,bisect; sys.path.insert(0,'tools')
import pe
from findcode import map_functions
b=sys.argv[1] if len(sys.argv)>1 else 'build/snap/all_ref'
O=pe.Image('orig/default.pe'); I=pe.Image(b+'.pe'); t=open(b+'.map',encoding='latin1').read()
x=sorted(dict(O.functions()).items()); y=sorted(dict(I.functions()).items()); nm={}; ob={}
for v,n,s in map_functions(t,I,True): nm.setdefault(v,s)
for l in t.splitlines():
    q=l.split()
    if len(q)>=5 and q[3]=='f' and ':' in q[0]: ob.setdefault(int(q[2],16),q[-1])
cov={}
for l in open('config/coverage_all.txt'):
    q=l.split(None,3); cov[int(q[0],16)]=q[3].strip() if len(q)>3 else ''
D=[]; N=collections.defaultdict(list)
for g,i,j,p,q in difflib.SequenceMatcher(None,[n for _,n in x],[n for _,n in y],False).get_opcodes():
    if g=='equal': continue
    D+=[(u,n,cov.get(u,'?')) for u,n in x[i:j]]
    for u,n in y[p:q]: N[nm.get(u,'?')].append((u,n))
F=[]
for u,n,s in D:
    if N.get(s): v,m=N[s].pop(0); F.append((ob.get(v,'?'),u,n,'%08x'%v,s))
    else: F.append(('retail only',u,n,'-',s))
for s,v in N.items():
    for u,n in v: F.append(('ours only: '+ob.get(u,'?'),u,n,'-',s))
c=collections.Counter(f[0] for f in F); print(len(F),'entries;',' '.join('%s:%d'%k for k in c.most_common(30)))
for f in sorted(F,key=lambda f:(f[0].startswith(('retail','ours')),f[0],f[1])): print('%-30s %08x %6d %8s %s'%(f[0][:30],f[1],f[2],f[3],f[4][:90]))
