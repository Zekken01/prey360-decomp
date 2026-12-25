# callgraph.py [-c]: the calls between functions as the source has them, before any inlining, and what follows from them.
# The linker emits the functions of an object by call depth (a function that calls nothing first), and at equal depth
# from the last definition in the file to the first. -c compiles every file without optimisation into build/cg first.
import sys,os,struct,re,pickle; sys.path.insert(0,'tools')
import cc,xdk
from concurrent.futures import ThreadPoolExecutor
ROOT=xdk.ROOT; CG=os.path.join(ROOT,'build','cg')
def sources():
    return [l.strip() for f in ('idlib','game','engine') for l in open('config/files_%s.txt'%f) if l.strip()]
def out(src): return cc.obj_path(src).replace(os.sep+cc.OBJ_DIR+os.sep,os.sep+'cg'+os.sep)
def build(src):
    o=out(src); os.makedirs(os.path.dirname(o),exist_ok=True)
    fl=[{'/O2':'/Od','/Ob2':'/Ob0'}.get(x,x) for x in cc.FLAGS if x not in ('/GL','/Ot','/Oi','/wd4530')]+['/EHsc','/w']
    rc,t=xdk.run('cl',fl+(['/D__IDLIB__'] if os.sep+'idLib'+os.sep in os.path.abspath(src) else [])+['/Fo'+o,os.path.abspath(src)],cwd=ROOT,timeout=600)
    return src if rc else None
VT={}   # vtable -> functions in it
def read(path):
    """[(name, order, packaged, [callee, ...])] of one object; static functions get the object's name in front.
    A function whose address is taken counts as called; the name of a vtable stands for the use of that vtable."""
    d=open(path,'rb').read(); m,ns,_,sp,nsym,opt,_=struct.unpack('<HHIIIHH',d[:20]); st=sp+18*nsym
    def nm(b): return (d[st+struct.unpack('<I',b[4:])[0]:].split(b'\0',1)[0] if b[:4]==b'\0\0\0\0' else b.rstrip(b'\0')).decode('latin1')
    S=[]; i=0
    while i<nsym:
        e=d[sp+18*i:sp+18*i+18]; v,sec,ty,cl,na=struct.unpack('<IhHBB',e[8:]); S.append((nm(e[:8]),v,sec,ty,cl)); S+= [None]*na; i+=1+na
    tag=os.path.relpath(path,CG)+':'
    full=lambda s: (tag+s[0]) if s[4]==3 else s[0]
    F={}
    for s in S:
        # the unwind and catch parts of a function stand behind it: what they call counts for the function
        if s and s[2]>0 and s[3]==0x20 and not s[0].startswith(('__unwind$','__catch$')): F.setdefault(s[2],[]).append((s[1],full(s)))
    R=[]; n=0
    for k in range(ns):
        h=d[20+opt+40*k:60+opt+40*k]; ro,_,nr=struct.unpack('<IIH',h[24:34]); fl=struct.unpack('<I',h[36:40])[0]
        if k+1 not in F:
            v=[x for x in S if x and x[2]==k+1 and x[0].startswith('??_7')]
            if v:
                VT[v[0][0]]=[full(S[struct.unpack('<I',d[ro+10*j+4:ro+10*j+8])[0]]) for j in range(nr) if S[struct.unpack('<I',d[ro+10*j+4:ro+10*j+8])[0]][3]==0x20]
            continue
        L=sorted(F[k+1]); C=[[] for _ in L]
        if fl&0x01000000: nr=struct.unpack('<I',d[ro:ro+4])[0]
        for j in range(nr):
            va,ix,ty=struct.unpack('<IIH',d[ro+10*j:ro+10*j+10])
            if ix>=len(S) or not S[ix] or ty&0x1f in (18,): continue
            if S[ix][3]!=0x20 and not S[ix][0].startswith('??_7'): continue
            q=max((z for z in range(len(L)) if L[z][0]<=va),default=0); C[q].append(full(S[ix]))
        for (v,s),c in zip(L,C): R.append((s,n,bool(fl&0x1000),c)); n+=1
    return R
def graph():
    p=os.path.join(CG,'graph.pickle'); G={}; W={}
    from match import link_key
    for s in sorted(sources(),key=lambda s:link_key(cc.obj_path(s))):    # a packaged function belongs to the first object that has it
        o=out(s)
        if not os.path.exists(o): print('no object for',s); continue
        for name,n,com,c in read(o):
            W.setdefault(name,(s,n,com)); G.setdefault(name,list(dict.fromkeys(c)))
    return G,W
def levels(G):
    """depth of each function in the condensed graph"""
    sys.setrecursionlimit(100000); idx={}; low={}; st=[]; on=set(); comp={}; order=[]
    def go(v):
        work=[(v,iter(G.get(v,())))]; idx[v]=low[v]=len(idx); st.append(v); on.add(v)
        while work:
            u,it=work[-1]
            for w in it:
                if w not in G: continue
                if w not in idx: idx[w]=low[w]=len(idx); st.append(w); on.add(w); work.append((w,iter(G[w]))); break
                if w in on: low[u]=min(low[u],idx[w])
            else:
                work.pop()
                if work: low[work[-1][0]]=min(low[work[-1][0]],low[u])
                if low[u]==idx[u]:
                    c=[]
                    while True:
                        w=st.pop(); on.discard(w); comp[w]=len(order); c.append(w)
                        if w==u: break
                    order.append(c)
    for v in G:
        if v not in idx: go(v)
    H=[0]*len(order)
    for i,c in enumerate(order):
        H[i]=max([H[comp[w]]+1 for v in c for w in G[v] if w in comp and comp[w]!=i],default=0)
    return {v:H[comp[v]] for v in G}
if __name__=='__main__':
    S=sources()
    if '-c' in sys.argv:
        with ThreadPoolExecutor(12) as ex: bad=[x for x in ex.map(build,S) if x]
        print(len(S)-len(bad),'compiled; failed:',bad)
    G,W=graph(); H=levels(G); print(len(G),'functions',sum(map(len,G.values())),'calls, deepest',max(H.values()))
    pickle.dump((G,W,H,VT),open(os.path.join(CG,'graph.pickle'),'wb'))
