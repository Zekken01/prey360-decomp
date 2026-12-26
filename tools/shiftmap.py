"""Where +k further names inside a function, or inside one that it inlines, change the remaining differences.

Usage: python tools/shiftmap.py <text in the symbol> <file:Class::Inlined,...> <values of k, python> <which: 0.. the inlined ones, -1 itself, python>
       python tools/shiftmap.py TraceTrmThroughNode src/cm/x.cpp:C::A,src/cm/x.cpp:C::B 'range(0,17)' '[-1,1]'

For measuring only: such names never go into the source. The columns are groups of neighbouring instructions that differ in any row. A group
that some k clears differs by the count of names before it (the pattern usually repeats every 8). A group that no k clears has another cause: look
there for another form of the source (where a variable is declared, how a value is read). Needs a small link in config/context.txt.
"""
import sys; sys.path.insert(0,'tools')
from calleeclimb import *
from variants import _regs, _based
from concurrent.futures import ThreadPoolExecutor
sym,us,ks,ws=sys.argv[1],sys.argv[2],eval(sys.argv[3]),eval(sys.argv[4]); U=[Unit(x) for x in us.split(',')]
M=Clones(sym,U); base={u.full:u.old for u in U}; base['']=M.f.old; names=[u.full for u in U]+['']
def ins(t,k): p=t.index('\n',t.index('{'))+1; return t[:p]+''.join('	int zz%d = 1;\n'%z for z in range(k))+t[p:]
C=[(names[w],k) for w in ws for k in ks]; Z=max(6,60000//len(M.B)); B=M.B; bb=_based(B)
try:
    with ThreadPoolExecutor(4) as ex: R=[x for r in ex.map(lambda q:M.run([{**base,u:ins(base[u],k)} for u,k in C[q:q+Z]]),range(0,len(C),Z)) for x in r]
finally: M.close()
import collections
P_={}
for c,A in zip(C,R):
    if A is None or len(A)!=len(B): P_[c]=None; continue
    ba=_based(A); P_[c]={i for i in range(len(B)) if _regs(A[i])!=_regs(B[i]) or A[i]!=B[i] and not ba[i] and not bb[i] and A[i][0]!='b'}
allp=sorted(set().union(*[p for p in P_.values() if p]))
# groups of neighbouring places
G=[]
for i in allp:
    if G and i-G[-1][-1]<=14: G[-1].append(i)
    else: G.append([i])
va=int(M.f.va,16)
print('groups',' '.join('%05x(%d)'%((va+4*g[0])&0xfffff,len(g)) for g in G))
for c in C: print('%-14s+%-3d'%(c[0].split('::')[-1][:14] or 'itself',c[1]),' '.join('%2s'%(sum(i in P_[c] for i in g) or '.') for g in G) if P_[c] is not None else 'length')
