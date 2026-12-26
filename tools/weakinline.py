"""Per open function, the inline functions it uses that few equal functions use, before any inlining.

A header function that many equal functions inline is proven; one that only open functions use is a suspect.
Usage: python tools/callgraph.py -c, then python tools/weakinline.py [most equal users, default 5]
"""
import pickle,sys,re
sys.path.insert(0,'build')
G,W,H,VT=pickle.load(open('build/cg/graph.pickle','rb'))
op=[l.split() for l in open('build/real.txt')]; O={q[-1] for q in op}
eq={l.split()[-1] for l in open('config/match_all.txt',encoding='latin1') if l.split()[0] in('MASKED','EXACT') }-O
com=lambda f: f in W and W[f][2]
def inl(f,seen):
    for c in G.get(f,()):
        if com(c) and c not in seen: seen.add(c); inl(c,seen)
    return seen
U={}
for f in G:
    for c in inl(f,set()): U.setdefault(c,set()).add(f)
mx=int(sys.argv[1]) if len(sys.argv)>1 else 5
for q in op:
    f=q[-1]
    if f not in G: print('--',f,'not in graph'); continue
    r=[]
    for c in inl(f,set()):
        us=U[c]; e=sum(u in eq for u in us if not com(u)); o=sum(u in O for u in us)
        if e<=mx: r.append((e,o,c))
    if r: print('==',q[0],q[1],f[:60])
    for e,o,c in sorted(r): print('     equal %d open %d  %s'%(e,o,c[:90]))
