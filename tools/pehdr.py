"""The PE header and section table of a link beside retail's.

Usage: python tools/pehdr.py [image.pe]     (default build/link/all_ref.pe)
"""
import sys,struct; sys.path.insert(0,'tools')
import pe
def hdr(p):
    d=open(p,'rb').read(); o=struct.unpack('<I',d[60:64])[0]; m,ns,ts,_,_,opt,ch=struct.unpack('<HHIIIHH',d[o+4:o+24]); q=d[o+24:o+24+opt]
    F=[('magic',0,'H'),('linkmaj',2,'B'),('linkmin',3,'B'),('code',4,'I'),('init',8,'I'),('uninit',12,'I'),('entry',16,'I'),('basecode',20,'I'),('basedata',24,'I'),('imagebase',28,'I'),('secalign',32,'I'),('filealign',36,'I'),('osmaj',40,'H'),('osmin',42,'H'),('imgmaj',44,'H'),('imgmin',46,'H'),('submaj',48,'H'),('submin',50,'H'),('imagesize',56,'I'),('hdrsize',60,'I'),('checksum',64,'I'),('subsys',68,'H'),('dll',70,'H'),('stackres',72,'I'),('stackcom',76,'I'),('heapres',80,'I'),('heapcom',84,'I')]
    h={n:struct.unpack_from('<'+t,q,a)[0] for n,a,t in F}; h['machine']=m; h['characteristics']=ch
    h['dirs']=[struct.unpack_from('<II',q,96+8*i) for i in range(16)]
    s=[(d[o+24+opt+40*i:o+24+opt+40*i+8].rstrip(b'\0').decode(),)+struct.unpack_from('<IIII',d,o+24+opt+40*i+8)+(struct.unpack_from('<I',d,o+24+opt+40*i+36)[0],) for i in range(ns)]
    return h,s,d
A,sa,da=hdr('orig/default.pe'); B,sb,db=hdr(sys.argv[1] if len(sys.argv)>1 else 'build/link/all_ref.pe')
for k in A:
    if k!='dirs' and A[k]!=B[k]: print('%-16s retail %#10x ours %#10x'%(k,A[k],B[k]))
for i,(x,y) in enumerate(zip(A['dirs'],B['dirs'])):
    if x!=y: print('dir %2d retail %#x,%#x ours %#x,%#x'%((i,)+x+y))
print('%-10s %28s   %28s'%('section','retail rva size raw flags','ours'))
for i in range(max(len(sa),len(sb))):
    f=lambda s:'%-9s %8x %8x %8x %8x'%(s[i][0],s[i][2],s[i][1],s[i][3],s[i][5]) if i<len(s) else ''
    print('%-50s | %s'%(f(sa),f(sb)))
