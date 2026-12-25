# liborder.py [link base]: order of the library objects in the code section, retail against ours. A library object is linked when
# something first needs it, so the order shows in which order retail's objects mention library functions.
import sys,re,difflib; sys.path.insert(0,'tools')
b=sys.argv[1] if len(sys.argv)>1 else 'build/snap/all_ref'
def seq(L):
    o=[]
    for a,s in sorted(L):
        if not o or o[-1][1]!=s: o.append((a,s))
    return o
R=[]
for l in open('config/coverage_all.txt'):
    q=l.split(None,3)
    if q[2]=='LIB': m=re.match(r'(\w+)\.lib:(\S+)',q[3]); R.append((int(q[0],16),m[1].lower()+':'+m[2].lower()))
O=[]
for l in open(b+'.map',encoding='latin1'):
    q=l.split()
    if len(q)>=5 and q[3] in('f',) and ':' in q[-1] and ':' in q[0]: O.append((int(q[2],16),q[-1].lower()))
def order(L):
    """each object once, at its longest run of functions: packaged ones stand elsewhere"""
    run=[]
    for a,s in sorted(L):
        if run and run[-1][1]==s: run[-1][2]+=1
        else: run.append([a,s,1])
    best={}
    for a,s,n in run:
        if s not in best or n>best[s][0]: best[s]=(n,a)
    return [s for a,s in sorted((a,s) for s,(n,a) in best.items()) if '?' not in s]
r,o=order(R),order(O); print(len(r),'objects in retail,',len(o),'in ours')
for g,i,j,p,q in difflib.SequenceMatcher(None,r,o,False).get_opcodes():
    if g!='equal': print(g,'after',r[i-1] if i else '-','| retail',r[i:j][:14],'| ours',o[p:q][:14])
