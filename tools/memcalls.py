"""Which memory function each call reaches, ours against retail: memset, memcpy or the Xbox library's XMemSet, XMemCpy.

Usage: python tools/memcalls.py [link base]      (default build/snap/all_ref)

The comparison of functions masks call targets, so a function counts as equal with the wrong one of the four. Prints every
call that differs, and at the end how many were compared.
"""
import os, sys
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); sys.path.insert(0, 'tools')
from variants import *
import struct,re
base=sys.argv[1] if len(sys.argv)>1 else 'build/snap/all_ref'
I=pv.pe.Image(base+'.pe')
SYM={}; OBJ={}
for l in open(base+'.map',encoding='latin1'):
    m=re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+f?\s*(?:i\s+)?(\S+)?',l)
    if m: SYM.setdefault(int(m[2],16),m[1]); OBJ[m[1]]=(int(m[2],16),m[3])
RT={0x8230cc00:'XMemSet',0x8230cf88:'XMemCpy',0x822ebf80:'memset',0x822eba00:'memcpy'}
print({s:hex(OBJ[s][0]) for s in ('XMemSet','XMemCpy','memset','memcpy') if s in OBJ})
OT={OBJ[s][0]:s for s in ('XMemSet','XMemCpy','memset','memcpy') if s in OBJ}
def calls(im,a,n):
    b=im.read(a,n); r=[]
    for i in range(0,n-3,4):
        w=struct.unpack('>I',b[i:i+4])[0]
        if w>>26==18:
            d=w&0x3fffffc; d-=(d&0x2000000)<<1; r.append((i,((a+i+d) if not w&2 else d)&0xffffffff))
    return r
n=bad=tot=0
for l in open('config/coverage_all.txt'):
    q=l.split(None,3)
    if len(q)<4 or q[2]=='LIB': continue
    va=int(q[0],16); sz=int(q[1])
    s=next((x for x in q[3].split() if x in OBJ),None)
    if not s: continue
    A=calls(I,OBJ[s][0],sz); B=calls(pv.R,va,sz); n+=1
    if [i for i,_ in A]!=[i for i,_ in B]:
        if any(t in RT for _,t in B) and 'vxRenderDevice.obj' in str(OBJ[s][1]):
            print('shape differs %08x %s  ours %s retail %s'%(va,s,[OT[t] for _,t in A if t in OT],[RT[t] for _,t in B if t in RT]))
        continue
    for (i,x),(_,y) in zip(A,B):
        if x in OT or y in RT:
            tot+=1
            if OT.get(x)!=RT.get(y): bad+=1; print('%08x+%x %s: ours %s retail %s  (%s)'%(va,i,s,OT.get(x,hex(x)),RT.get(y,hex(y)),OBJ[s][1]))
print(n,'functions',tot,'calls',bad,'differ')
