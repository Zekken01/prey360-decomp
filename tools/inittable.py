"""Align the static initialisers (??__E...) of our retail-like link and of retail.

They stand in link order, one per global with a constructor or destructor, so differences show missing or extra cvars, events and
globals, a wrong order inside a file, and files that do or do not include the game header (its two constants, 15 and 999).

Usage: python tools/inittable.py [-seq text]     -seq lists both sequences for the entries containing text
"""
import sys,struct,re,difflib; sys.path.insert(0,'tools')
import pe; from match import ORIG; from findcode import map_functions
R=pe.Image(ORIG); W=pe.Image('build/snap/all_ref.pe'); S=lambda x:x-0x10000 if x&0x8000 else x
def sstr(I,t):
    try: b=I.read(t,64)
    except Exception: return None
    s=b.split(b'\0')[0]
    return s.decode()[:40] if len(s)>=1 and all(32<=c<127 for c in s) else None
def lit(I,a,n):
    hi={}; out=[]
    for i in range(0,n,4):
        x=struct.unpack('>I',I.read(a+i,4))[0]; op,D,ra=x>>26,x>>21&31,x>>16&31
        if op==15 and ra==0: hi[D]=x<<16&0xffffffff; continue
        if ra in hi and op in(14,48,50):
            t=(hi[ra]+S(x&0xffff))&0xffffffff
            try: b=I.read(t,64)
            except Exception: b=b''
            if op==48 and len(b)>3: out.append('%g'%struct.unpack('>f',b[:4])[0])
            else:
                s=sstr(I,t)
                if s and len(s)>2 and out.count(s)==0 and not re.search('BodySimple|undefined',s): out.append(s)
                elif len(b)>=16:
                    for v in struct.unpack('>4I',b[:16]):
                        if 0x82000000<=v<0x84000000:
                            q=sstr(I,v)
                            if q is not None and len(q)>2: out.append(q)
    return tuple(out)
m=sorted((a,z,x) for a,z,x in map_functions(open('build/snap/all_ref.map',encoding='latin1').read(),W) if x.startswith('??__E'))
def key(l,n):
    l=[x for x in l if not re.match(r'^(-?[\d.]+(e[-+]\d+)?|nan)$',x) or x in('15','999')]
    return tuple(l) if l else ('size',(n+1)//2*2 if n<60 else 99)
O=[(key(lit(W,a,z),z//4),x,a) for a,z,x in m]
# retail: split the initialiser region at function ends (blr or b ... followed by zero word or aligned start)
a0,a1=0x82905000,0x82932900; ws=struct.unpack('>%dI'%((a1-a0)//4),R.read(a0,a1-a0)); F=[]; st=0; i=0
while i<len(ws):
    w=ws[i]
    if w==0x4e800020 or (w>>26==18 and not w&1 and (lambda t:t<a0 or t>=a1)(a0+4*i+((w&0x3fffffc)^0x2000000)-0x2000000)):
        n=i-st+1; F.append((a0+4*st,n)); i+=1
        while i<len(ws) and ws[i]==0: i+=1
        st=i; continue
    i+=1
P=[(key(lit(R,a,4*n),n),a) for a,n in F]

o=[x[0] for x in O]; p_=[x[0] for x in P]
sm=difflib.SequenceMatcher(None,o,p_,False); print(len(O),len(P),sum(b.size for b in sm.get_matching_blocks()))
nm=lambda k:k[-1] if k[0]!='size' else str(k)
ours_only=[]; ret_only=[]
for op,i,j,p,q in sm.get_opcodes():
    if op!='equal': print('after',O[i-1][1][5:50] if i else '-',' BEFORE',O[j][1][5:50] if j<len(O) else '-','\n   OURS  ',[(o_[1][5:48]) if o_[0][0]=='size' else nm(o_[0]) for o_ in O[i:j]],'\n   RETAIL',[nm(x[0])+('@%x'%x[1] if x[0][0]=='size' or nm(x[0]) in('15','999') else '') for x in P[p:q]])
for op,i,j,p,q in sm.get_opcodes():
    pass
if '-seq' in sys.argv:
    t=sys.argv[-1]
    L=[k for k in o if any(t in y for y in k if isinstance(y,str))]; M=[k for k in p_ if any(t in y for y in k if isinstance(y,str))]
    print('OURS'); [print('  ',x) for x in L]; print('RETAIL'); [print('  ',x) for x in M]
