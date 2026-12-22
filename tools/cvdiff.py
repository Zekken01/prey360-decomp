# Compare the static idCVar objects of retail with the plain link: missing, extra and different ones.
import os,sys,struct,re
sys.path.insert(0,'tools'); import pe
from match import ORIG
LINK=os.environ.get('LINKDIR','build/link')
def load(path,vt):
    im=pe.Image(path); out=[]
    B=im.image_base
    def rd(a,n):
        try: return im.read(a,n)
        except Exception: return None
    def s(a):
        r=b''
        while 1:
            c=rd(a,1)
            if not c or c==b'\0': return r.decode('latin1')
            r+=c; a+=1
            if len(r)>300: return r.decode('latin1')
    key=struct.pack('>I',vt); d=im.data; p=d.find(key)
    while p>=0:
        if p%4==0:
            w=struct.unpack('>5I2f2I',d[p:p+36])
            if w[1]>B and rd(w[1],1):
                try: va=im.va(p)
                except Exception: va=p
                n=s(w[1])
                if re.match(r'^[A-Za-z_]\w*$',n): out.append((va,n,s(w[2]) if w[2] else None,w[4],w[5],w[6],s(w[3]) if w[3] else ''))
        p=d.find(key,p+4)
    return sorted(out)
m=re.search(r'\?\?_7idCVar@@6B@\s+([0-9a-f]{8})',open(LINK+'/all_plain.map',encoding='latin1').read())
R=load(ORIG,0x82074f28); O=load(LINK+'/all_plain.pe',int(m[1],16))
print(len(R),len(O))
rn=[x[1] for x in R]; on=[x[1] for x in O]
rd={x[1]:x for x in R}; od={x[1]:x for x in O}
print('--- missing from ours')
prev=None
for x in R:
    if x[1] not in od: print('%08x %-26s after %-24s %r fl=%x %g %g | %s'%(x[0],x[1],prev,x[2],x[3],x[4],x[5],x[6].replace('\n','\\n')))
    prev=x[1]
print('--- only ours'); prev=None
for x in O:
    if x[1] not in rd: print('%-26s after %s'%(x[1],prev))
    prev=x[1]
print('--- different')
for x in O:
    if x[1] in rd:
        y=rd[x[1]]
        if x[2:]!=y[2:]: print(x[1],'ours',x[2:],'retail',y[2:])
