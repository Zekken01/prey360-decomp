# surplus.py [link base]: functions in our link that no retail function is paired with, by object, largest first.
# A function whose code equals another one's (the linker folds those) or that belongs to a library is left out.
import sys; sys.path.insert(0,'tools')
import pe
from findcode import map_functions
b=sys.argv[1] if len(sys.argv)>1 else 'build/snap/all_ref'
I=pe.Image(b+'.pe'); t=open(b+'.map',encoding='latin1').read()
have=set()
for l in open('config/coverage_all.txt'):
    q=l.split(None,3)
    if len(q)>3: have|=set(q[3].split())
for l in open('config/open.txt'):
    have|=set(l.split())
obj={}
names={}
for l in t.splitlines():
    q=l.split()
    if len(q)>=4 and ':' in q[0] and len(q[2])==8:
        try: a=int(q[2],16)
        except ValueError: continue
        names.setdefault(a,[]).append(q[1]); obj[a]=q[-1]
R=[]
for a,n,s in map_functions(t,I):
    o=obj.get(a,'?')
    if o.count(':') or any(x in have for x in names.get(a,[s])): continue
    R.append((n,a,s,o))
R.sort(reverse=True)
print(len(R),'functions',sum(r[0] for r in R),'bytes')
for r in R: print('%6d %08x %-100s %s'%(r[0],r[1],r[2][:100],r[3]))
