"""Walk two blocks of initialised data together, ours and retail's, and print every place where the contents part.

Words that are addresses count as equal when they lead to the same string, or when both lead anywhere else.

Usage: python tools/dataalign.py <link base> <our start> <retail start> <length> [how many] (numbers in hex)
"""
import sys,re,struct,bisect; sys.path.insert(0,'tools'); import pe
R=pe.Image('orig/default.pe'); O=pe.Image(sys.argv[1]+'.pe'); oa,ra,n=(int(x,16) for x in sys.argv[2:5])
def st(I,a):
    if not 0x82000600<=a<0x820f6400: return 'P'
    b=I.read(a,40).split(b'\0')[0]
    return '"'+b.decode('latin1')[:28]+'"' if len(b)>1 and all(32<=c<127 or c in (9,10,13) for c in b) else 'P'
def W(I,a,n): return [st(I,w) if 0x82000000<=w<0x84200000 else w for w in struct.unpack('>%dI'%(n//4),I.read(a,n//4*4))]
a,b=W(O,oa,n),W(R,ra,n); mp=open(sys.argv[1]+'.map',encoding='latin1').read()
Y=sorted({(int(m[2],16),m[1],m[3].split()[-1]) for m in re.finditer(r'^ [0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(\S.*)$',mp,re.M)}); A=[y[0] for y in Y]
def nm(x): i=bisect.bisect_right(A,x)-1; return '%s+%x %s'%(Y[i][1][:44],x-Y[i][0],Y[i][2])
i=j=out=0; same=0; M=int(sys.argv[5]) if len(sys.argv)>5 else 40
while i<len(a) and j<len(b) and out<M:
    if a[i]==b[j]: i+=1; j+=1; same+=1; continue
    best=None
    for d in range(1,3000):
        for x,y in ((i+d,j+d),(i+d,j),(i,j+d)):
            k=a[x:x+8]
            if len(k)==8 and k==b[y:y+8] and len({v for v in k if v not in (0,'P')})>=2: best=(x,y); break
        if best: break
    out+=1; f=lambda L:' '.join('%x'%v if not isinstance(v,str) else v for v in L)
    if not best: print('lost: ours %08x retail %08x %s | %s | %s'%(oa+4*i,ra+4*j,nm(oa+4*i),f(a[i:i+8]),f(b[j:j+8]))); break
    x,y=best; print('ours %08x +%-4x retail %08x +%-4x %-60s | %s | %s'%(oa+4*i,4*(x-i),ra+4*j,4*(y-j),nm(oa+4*i),f(a[i:min(x,i+6)]),f(b[j:min(y,j+6)]))); i,j=x,y
print('%d words the same; reached ours %08x retail %08x'%(same,oa+4*i,ra+4*j))
