# swapsig.py: where commutative operands stand in the other order than in retail
import sys,re,difflib; sys.path.insert(0,'build'); sys.path.insert(0,'tools')
import pv
from near2 import dis
COM={'lwzx':(1,2),'lhzx':(1,2),'lbzx':(1,2),'lhax':(1,2),'lfsx':(1,2),'ldx':(1,2),'stwx':(1,2),'stbx':(1,2),'sthx':(1,2),'stfsx':(1,2),'stdx':(1,2),'add':(1,2),'or':(1,2),'and':(1,2),'xor':(1,2),'mullw':(1,2),'fadds':(1,2),'fmuls':(1,2),'fadd':(1,2),'fmul':(1,2),
     'fmadds':(1,2),'fmsubs':(1,2),'fnmsubs':(1,2),'fmadd':(1,2),'fmsub':(1,2),'fnmsub':(1,2)}
def code(img,a,n):
    K=[];O=[]
    for i in range(n):
        x=str(dis(img.read(a+4*i,4),a+4*i)); p=re.split(r'[ ,()]+',x.strip()); o=None
        if p[0] in COM and len(p)>3:
            i1,i2=COM[p[0]][0]+1,COM[p[0]][1]+1; r=(p[i1],p[i2]); o=r; p[i1],p[i2]=sorted(r)
        k=p[0]+' '+' '.join(q if re.match(r'[rf]\d+$|cr\d',q) else '#' for q in p[1:]) if p[0] not in('b','bl') else p[0]
        K.append(k);O.append(o)
    return K,O
_R={}
def sig(I,f,s,va,size):
    a,n=f[s]; K,O=code(I,a,n//4)
    if va not in _R: _R[va]=code(pv.R,int(va,16),size//4)
    k,o=_R[va]; bad=[];tot=0
    for t,i,j,p,r in difflib.SequenceMatcher(None,K,k,False).get_opcodes():
        if t!='equal': continue
        for z in range(j-i):
            if O[i+z] and O[i+z][0]!=O[i+z][1]:
                tot+=1
                if O[i+z]!=o[p+z]: bad.append('%x'%((int(va,16)+4*(p+z))&0xfffff))
    return tot,bad
def diff(I,f,s,va,show,out):
    if s not in f: return 'missing'
    t,b=sig(I,f,s,va,pv.SZ[va]); out.append('     '+' '.join(b[:40])); return '%d of %d swapped'%(len(b),t)
