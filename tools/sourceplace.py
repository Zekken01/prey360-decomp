# sourceplace.py [file.cpp ...]: compares retail's order of functions with the one the source should give (callgraph.py).
#   place  the function has the right depth but stands at the wrong point of the file: it belongs between the two named
#   depth  no place in the file explains it: retail's function calls something else, or its helpers differ
import sys,os,pickle,collections,bisect; sys.path.insert(0,'tools')
import cc
from match import link_key
G,W,H,VT=pickle.load(open('build/cg/graph.pickle','rb')); G={v:[w for w in c if w in W and w!=v] for v,c in G.items()}
files=sorted({W[k][0] for k in W},key=lambda s:link_key(cc.obj_path(s)))
byf=collections.defaultdict(list)
for k in W: byf[W[k][0]].append(k)
def order(src=None):
    o=[]
    for f in files[::-1]: o+=sorted(byf[f],key=lambda k:-W[k][1]) if not src or f not in src else src[f]
    return o
def comps():
    idx={};low={};st=[];on=set();comp={};c=0
    for v0 in G:
        if v0 in idx: continue
        work=[(v0,iter(G[v0]))]; idx[v0]=low[v0]=len(idx); st.append(v0); on.add(v0)
        while work:
            u,it=work[-1]
            for w in it:
                if w not in idx: idx[w]=low[w]=len(idx); st.append(w); on.add(w); work.append((w,iter(G[w]))); break
                if w in on: low[u]=min(low[u],idx[w])
            else:
                work.pop()
                if work: low[work[-1][0]]=min(low[work[-1][0]],low[u])
                if low[u]==idx[u]:
                    while True:
                        w=st.pop(); on.discard(w); comp[w]=c
                        if w==u: break
                    c+=1
    return comp
C=comps(); need={v:[w for w in G[v] if C[w]!=C[v]] for v in G}
def passes(o):
    done=set(); P={}; Q={}; left=o; n=k=0
    while left:
        k+=1; nxt=[]
        for v in left:
            if all(w in done for w in need[v]): P[v]=n; Q[v]=k; done.add(v); n+=1
            else: nxt.append(v)
        if len(nxt)==len(left): break
        left=nxt
    return P,Q
def retail():
    R=collections.defaultdict(list); st=collections.defaultdict(list)
    for k in W:
        if ':' in k: st[k.split(':',1)[1]].append(k)
    for l in open('config/coverage_all.txt'):
        q=l.split(None,3)
        if len(q)<4 or q[2]=='LIB': continue
        for s in q[3].split():
            k=s if s in W else (st[s][0] if len(st.get(s,()))==1 else None)
            if k:
                if not W[k][2]: R[W[k][0]].append((int(q[0],16),k))
                break
    return {f:[k for a,k in sorted(set(v))] for f,v in R.items()}
def lis(v):
    tail=[]; idx=[]; prev=[-1]*len(v)
    for i,x in enumerate(v):
        k=bisect.bisect_left(tail,x)
        if k==len(tail): tail.append(x); idx.append(i)
        else: tail[k]=x; idx[k]=i
        prev[i]=idx[k-1] if k else -1
    o=set(); i=idx[-1] if idx else -1
    while i>=0: o.add(i); i=prev[i]
    return o
if __name__=='__main__':
    A=[x for x in sys.argv[1:] if x[0]!='-']; P,Q=passes(order()); R=retail(); tot=collections.Counter()
    # with -m <output of moves.py>: only the functions that a real link also has at another place
    only=None
    if '-m' in sys.argv:
        A=A[1:]; only={l.split(None,4)[4].split()[0] for l in open(sys.argv[sys.argv.index('-m')+1]).read().splitlines()[1:] if l.split()[0].endswith('.obj') or l.split()[0]=='module'}
    def key(k):
        import re,defsort
        s=k.split(':',1)[-1] if ':' in k else k
        m=re.match(r'\?\?([01])(\w+)@@',s)
        if m: return m[2]+'::'+('~' if m[1]=='1' else '')+m[2]
        m=re.match(r'\?(\w+)@(\w+)@@',s)
        if m: return m[2]+'::'+m[1]
        m=re.match(r'\?(\w+)@@Y',s)
        return m[1] if m else s
    def which(k,f):
        v=sorted((j for j in byf[f] if key(j)==key(k) and not W[j][2]),key=lambda j:W[j][1]); return v.index(k)
    for f in files:
        if A and f not in A or f not in R: continue
        r=list(dict.fromkeys(R[f])); keep=lis([P[k] for k in r]); bad=[i for i in range(len(r)) if i not in keep]
        if not bad: continue
        out=[]; job=[]; before={}
        for i in bad:
            if only is not None and r[i].split(':',1)[-1] not in only and not any(r[i].split(':',1)[-1].startswith(x) for x in only if len(x)>=88): continue
            a=next((r[j] for j in range(i-1,-1,-1) if j in keep),None); b=next((r[j] for j in range(i+1,len(r)) if j in keep),None); k=r[i]
            ok=(a is None or Q[a]<=Q[k]) and (b is None or Q[k]<=Q[b])
            tot['place' if ok else 'depth']+=1
            if ok and '-w' in sys.argv:
                if a and Q[a]==Q[k]: y=before.get(a,a); job.append((key(k),which(k,f),'before',key(y),which(y,f))); before[a]=k
                elif b: job.append((key(k),which(k,f),'after',key(b),which(b,f)))
            out.append('   %-5s %2d #%3d %-62s | %2d #%3d %-40s | %2d #%3d %s'%('place' if ok else 'depth',Q[k],W[k][1],k[-62:] if ':' in k else k[:62],Q.get(a,0),W[a][1] if a else 0,(a or '')[:40],Q.get(b,0),W[b][1] if b else 0,(b or '')[:40]))
        if not out: continue
        if job:
            import defsort
            for x in defsort.move(f,job): out.append('      '+x)
        print(f,len(r),'functions,',len(bad),'misplaced'); print('\n'.join(out))
    print(dict(tot))
