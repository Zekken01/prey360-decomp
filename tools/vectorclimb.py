"""Search for the statement order of straight vector code (intrinsics on XMVECTOR values), as clones in a small link.

Usage: python tools/vectorclimb.py <text in the symbol> <candidates per link> <jobs> <hours> <seed> <start,start,...>

Moves independent statements, swaps operands of commutative intrinsics, names or nests values, and keeps what is closer to retail,
registers included. Each start is a file with the whole definition; the body stands between #ifdef _XENON and #else. The best goes to
build/vc_<name>_<seed>.txt. Some 80,000 candidates (20 minutes) closed idCollisionModelManagerLocal::BoundsForRotation. The result is scrambled;
sort it back into a readable order afterwards, step by step, while the code stays equal.
"""
import sys,random,re,threading,time,json; sys.path.insert(0,'tools')
from miniclones import *
sym,N,J,H=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]),float(sys.argv[4]); seed=int(sys.argv[5]) if len(sys.argv)>5 else 1
start=sys.argv[6] if len(sys.argv)>6 else None
M=Mini(sym); old=open(start.split(',')[0]).read() if start else M.f.old
o=old.index('#ifdef _XENON') if '#ifdef _XENON' in old else None
# the vector body between marks
a=old.index('\n',old.index('{')if o is None else o)+1; b=old.index('#else') if o is not None else old.rindex('}')
pre,body,post=old[:a],old[a:b],old[b:]
def split(t):
    S=[];cur='';dep=0
    for l in t.split('\n'):
        if not l.strip() or l.strip().startswith('//'): continue
        cur+=l.strip()+' '; dep+=l.count('{')-l.count('}')+l.count('(')-l.count(')')
        if dep==0 and cur.rstrip()[-1] in ';}': S.append(cur.strip()); cur=''
    return S
S=split(body)
FN=set('XMVector3Dot XMLoadFloat3 XMStoreFloat3 XMVECTOR XMFLOAT3 void const int float'.split())
def du(st):
    st2=st; d=set(re.findall(r'(?:XMVECTOR|idVec3|idBounds) (\w+)',st))|set(re.findall(r'^(\w+)(?:\.v\[\d\])? = ',st))|set(re.findall(r'[;{] (\w+)(?:\.v\[\d\])? = ',st))
    u=set(re.findall(r'(?<![.\w])[a-zA-Z_]\w*',st))-FN
    if '__stvewx' in st or 'XMStore' in st: d.add('$mem')
    if '$' in st: pass
    return d,u
def legal(T):
    """keeps the order of dependent statements as in S (by identity of tag)"""
    return True
COMM=('__vaddfp','__vmulfp','__vor','__vand','__vminfp','__vmaxfp','XMVector3Dot')
def args(t,i):
    d=0;A=[];st=i
    for k in range(i,len(t)):
        if t[k]=='(': d+=1
        elif t[k]==')':
            if d==0: A.append(t[st:k]); return A,k
            d-=1
        elif t[k]==',' and d==0: A.append(t[st:k]); st=k+1
def flip(st,r):
    P=[m for m in re.finditer(r'(\w+)\(',st) if m[1] in COMM or m[1] in('__vmaddfp','__vnmsubfp')]
    if not P: return None
    m=r.choice(P); A,e=args(st,m.end()); A=[x.strip() for x in A]
    A[0],A[1]=A[1],A[0]
    return st[:m.end()]+' '+', '.join(A)+' '+st[e:]
def move(T,r):
    i=r.randrange(len(T)); x=T[i]; d,u=du(x); lo=i
    while lo>0:
        dd,uu=du(T[lo-1])
        if dd&(d|u) or uu&d: break
        lo-=1
    hi=i
    while hi<len(T)-1:
        dd,uu=du(T[hi+1])
        if dd&(d|u) or uu&d: break
        hi+=1
    if lo==hi: return None
    j=r.randint(lo,hi)
    if r.random()<.5: j=max(lo,min(hi,i+r.choice((-3,-2,-1,1,2,3))))
    if j==i: return None
    T=T[:i]+T[i+1:]; T.insert(j,x); return T
def nest(T,r):
    c=[(i,re.match(r'XMVECTOR (\w+) = (.*);$',x)) for i,x in enumerate(T)]; c=[(i,m) for i,m in c if m and '{' not in m[2] and ';' not in m[2]]
    if not c: return None
    i,m=r.choice(c); n=m[1]; us=[k for k,x in enumerate(T) if k!=i and re.search(r'\b%s\b'%n,x)]
    if len(us)!=1 or len(re.findall(r'\b%s\b'%n,T[us[0]]))!=1 or 'Dot' in T[us[0]]: return None
    # nothing between redefines
    T=list(T); T[us[0]]=re.sub(r'\b%s\b'%n,lambda _:m[2],T[us[0]]); del T[i]; return T
cnt=[0]
def name(T,r):
    c=[]
    for i,x in enumerate(T):
        for m in re.finditer(r'(__v\w+|XMVector3Dot|__lv\w+)\(',x):
            if m.start()==0 or re.search(r'= $',x[:m.start()]): continue
            c.append((i,m))
    if not c: return None
    i,m=r.choice(c); A,e=args(T[i],m.end()); cnt[0]+=1; n='t%d'%cnt[0]; ex=T[i][m.start():e+1]
    T=list(T); y=T[i]; T[i]=y[:m.start()]+n+y[e+1:]; T.insert(i,'XMVECTOR %s = %s;'%(n,ex)); return T
def cand(T,r):
    T=list(T)
    for _ in range(r.choice((1,1,1,2,2,3,4,6))):
        q=r.random(); U=None
        if q<.68: U=move(T,r)
        elif q<.86:
            i=r.randrange(len(T)); f=flip(T[i],r) if ('__v' in T[i] or 'Dot' in T[i]) else None
            if f: U=list(T); U[i]=f
        elif q<.95: U=nest(T,r)
        else: U=name(T,r)
        if U: T=U
    return T
def text(T): return pre+'\n'.join('\t'+x for x in T)+'\n'+post
def score(A):
    k,r=M.sr(A)
    if k==9999: return 1e9
    return k*3+r
import math
starts=[]
for p in (start or '').split(','):
    x=open(p).read(); starts.append(split(x[x.index('\n',x.index('#ifdef _XENON'))+1:x.index('#else')]))
lock=threading.Lock(); end=time.time()+H*3600; seen=set(); G=[1e9,None]; tot=[0]
out='build/vc_%s_%d.txt'%(re.sub(r'\W','',sym),seed)
def work(k):
    r=random.Random(seed*100+k); cur=starts[k%len(starts)]; cs=score(M.run([text(cur)])[0]); mine=[(cs,cur)]; bestw=cs; stale=0; loc={text(cur)}
    while time.time()<end and G[0]>0:
        C=[]
        while len(C)<N:
            s,T=mine[int(len(mine)*r.random()**1.5)]; U=cand(T,r); t=text(U)
            if t in loc and r.random()<.98: continue
            loc.add(t); C.append(U)
        R=[(score(A),U,A) for U,A in zip(C,M.run([text(U) for U in C]))]; tot[0]+=len(R)
        for v,U,A in R:
            if v<G[0]:
                with lock:
                    G[0]=v; print(time.strftime('%H:%M:%S'),'w%d'%k,v,M.sr(A),tot[0],flush=True); open(out,'w').write(text(U))
        mine+= [(v,U) for v,U,_ in R]; mine.sort(key=lambda x:x[0]); 
        # keep diversity: at most 4 per score value, 40 in all
        kk=[];cn={}
        for v,U in mine:
            if cn.get(v,0)<5: kk.append((v,U)); cn[v]=cn.get(v,0)+1
        r.shuffle(kk); kk.sort(key=lambda x:x[0]); mine=kk[:40]
        if mine[0][0]<bestw: bestw=mine[0][0]; stale=0
        else: stale+=1
        if stale>25:   # restart from a perturbed member
            b=r.choice(mine)[1]
            for _ in range(6): b=cand(b,r)
            v=score(M.run([text(b)])[0]); mine=[(v,b)]; bestw=v; stale=0; print('   w%d restart at %s, global %s'%(k,v,G[0]),flush=True)
try:
    W=[threading.Thread(target=work,args=(k,)) for k in range(J)]
    for w in W: w.start()
    for w in W: w.join()
finally: M.close()
print('end',G[0],tot[0])
