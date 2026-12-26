"""Real differences behind register differences: instructions whose operands come from another definition than in retail.

Usage: python tools/valueflow.py <text in the symbol | all> [link base, default build/snap/all_ref]

A score counts "stw r24, 0x34(r31)" as equal on both sides even if r24 holds `this` here and 0 in retail. This follows the values through the
aligned code in a straight line (copies, stack slots, zero) and prints the instructions where they part: [ours] / [retail], as indexes
of the defining instruction. Equal code from another cause (order of sums, load order) shows up too, so read the list, do not count it.
idDeclFile::ParseBuffer was closed with it: retail clears sourceFile, ours stored this.
"""
import sys,re,difflib; sys.path.insert(0,'tools')
from variants import *
from variants import _key
import pe
def flow(L):
    """per instr: list of (def index or initial reg) per register use, in operand order; stack slots too"""
    cur={}; out=[]
    for n,x in enumerate(L):
        p=re.split(r'[ ,()]+',x.strip(') ')); op=p[0]
        regs=[r for r in p[1:] if re.fullmatch(r'[rfv]\d+',r)]
        store=op[:2]=='st' or op[:5]=='stvew'; cmpx=op[:3] in('cmp','fcm') or op in('mtctr','mtlr','tw','twi') or op[:4]=='dcbt'
        if store or cmpx or not regs or op[0]=='b': use=regs; d=None
        else: d=regs[0]; use=regs[1:]
        slot=None
        m=re.search(r'(-?0x[0-9a-f]+|-?\d+)\(r1\)',x)
        u=[cur.get(r,r) for r in use if r!='r1']
        if m and not store: u.append(cur.get('s'+m[1],'slot'))
        out.append(u)
        # copies are transparent
        if op in('mr','fmr') or op=='vor' and len(regs)==3 and regs[1]==regs[2]: cur[d]=cur.get(use[0],use[0]) ; continue
        if op=='li' and x.split()[-1] in('0',): cur[d]='zero'; continue
        if d: cur[d]=n
        if m and op[:2]=='lw' or m and op[:2] in('lf','ld'): cur[d]=cur.get('s'+m[1],n)
        if m and store: cur['s'+m[1]]=cur.get(regs[0],regs[0])
        if op=='bl' or op=='bctrl':
            for r in list(range(0,1))+list(range(3,13)): cur['r%d'%r]='call%d'%n if r==3 else 'junk'
            for r in range(0,14): cur['f%d'%r]='call%d'%n if r==1 else 'junk'
    return out
def rows(sym,base='build/snap/all_ref',txt=None):
    q=next(l.split() for l in open('config/open.txt') if sym in l.split()[-1]); s=q[-1]; v=int(q[2],16)
    I=pe.Image(base+'.pe'); f={n:(a,z) for a,z,n in pv.map_functions(open(base+'.map',encoding='latin1').read(),I)}
    if s not in f: return print('missing',s)
    A=code(I,*f[s]); B=code(pv.R,v,pv.SZ[q[2]]); return comp(A,B,v)
def comp(A,B,v=0,most=40):
    FA,FB=flow(A),flow(B); al={}; SM=difflib.SequenceMatcher(None,[_key(x) for x in A],[_key(x) for x in B],False)
    ops=SM.get_opcodes()
    for op,i,j,p,q in ops:
        if op=='equal':
            for z in range(j-i): al[i+z]=p+z
    def nm(u): 
        if isinstance(u,int): return al.get(u,'?%d'%u)
        m=re.match(r'call(\d+)',u) if isinstance(u,str) else None
        return 'call%s'%al.get(int(m[1]),'?') if m else u
    n=0
    for a,b in al.items():
        ua=[nm(u) for u in FA[a]]; ub=FB[b]
        if ua!=ub and sorted(map(str,ua))!=sorted(map(str,ub)):
            n+=1
            if n<=most: print('%4d %-34s| %05x %-34s  %s / %s'%(a,A[a],(v+4*b)&0xfffff,B[b],ua,ub))
    return n
if __name__=='__main__':
    b=sys.argv[2] if len(sys.argv)>2 else 'build/snap/all_ref'
    if sys.argv[1]=='all':
        for l in open('config/open.txt'): print('=====',l.strip()[:110]); rows(l.split()[-1],b)
    else: print(rows(sys.argv[1],b), 'instructions')
