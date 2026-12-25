# defsort.py <file.cpp> [-w]: puts the function definitions of a file in the reverse of their order in retail.
# The compiler emits the functions of a file from the last to the first (a callee before its caller), so this order of
# definitions gives retail's order of code. For files whose original order is unknown, that is Venom's own.
# Everything that is not a function (globals, types, macros) keeps its order and goes before the first function that
# follows it in the file as it is; prototypes are added for plain functions that are now used before their definition.
import sys,re,os
def chunks(s):
    """[(kind, name, text)]; kind f for one function definition, o for anything else"""
    L=s.split('\n'); out=[]; cur=[]; depth=0; cond=0; com=False; st=[]
    def flush():
        if cur: out.append('\n'.join(cur)); cur.clear()
    for l in L:
        cur.append(l); t=re.sub(r'"(\\.|[^"\\])*"|\'(\\.|[^\'\\])*\'','""',l)
        if com:
            if '*/' in t: com=False; t=t.split('*/',1)[1]
            else: continue
        t=re.sub(r'/\*.*?\*/','',t); t=t.split('//')[0]
        if '/*' in t: com=True; t=t.split('/*')[0]
        if re.match(r'\s*#\s*if',t): cond+=1; st.append([depth,None]); continue
        if re.match(r'\s*#\s*el',t): st[-1][1]=depth if st[-1][1] is None else st[-1][1]; depth=st[-1][0]; continue    # the first branch counts
        if re.match(r'\s*#\s*endif',t):
            cond-=1; b=st.pop(); depth=b[1] if b[1] is not None else depth
            if cond==0 and depth==0: flush()
            continue
        if re.match(r'\s*#',t): 
            if cond==0 and depth==0 and not l.endswith('\\'): flush()
            continue
        depth+=t.count('{')-t.count('}')
        if depth==0 and cond==0 and (t.rstrip().endswith(('}',';')) ): flush()
    flush(); R=[]
    for c in out:
        b=re.sub(r'/\*.*?\*/','',c,flags=re.S); b=re.sub(r'//[^\n]*','',b)
        heads=[m for m in re.finditer(r'(?m)^(?!\s|#|struct|class|enum|typedef|union|extern\s*"C"\s*\{|static const \w+ \w+\[)([\w\s\*&<>:,~]*?[\w\*&]\s*?[\*&\s])?((?:\w+::)*(?:~?\w+|operator\s*\S+?))\s*\(([^;{}]*?)\)\s*(?:const)?\s*(?::[^{;]*)?\{',b) if m[2] not in ('if','for','while','switch')]
        g=re.match(r'((?:\s|//[^\n]*\n|/\*.*?\*/)*)(#\s*if[^\n]*)\n(.*)\n(#\s*endif[^\n]*)\s*$',c,re.S)
        if len(heads)>1 and g and plain(g[3]):
            # a guarded block with several functions: each gets a guard of its own
            for k,nm,x,sg,h in chunks(g[1]+g[3]): R.append((k,nm,('\n' if x.startswith('\n') else '')+g[2]+'\n'+x.strip('\n')+'\n'+g[4],sg,h) if x.strip() else (k,nm,x,sg,h))
            continue
        if len(heads)>1 and len({m[2] for m in heads})==1: heads=heads[:1]    # two versions of one function
        R.append(('f' if len(heads)==1 and b.rstrip().endswith(('}','#endif')) else 'o',heads[0][2] if len(heads)==1 else None,c,heads[0].group(0)[:-1].strip() if len(heads)==1 else '',len(heads)))
    return R
def plain(s):
    """no #else that belongs to the block around s, and s is balanced"""
    d=0
    for l in s.split('\n'):
        if re.match(r'\s*#\s*if',l): d+=1
        elif re.match(r'\s*#\s*endif',l):
            d-=1
            if d<0: return False
        elif d==0 and re.match(r'\s*#\s*el',l): return False
    return d==0
G=re.compile(r'(\s*)(#\s*if[^\n]*)\n(.*)\n(#\s*endif[^\n]*)\s*$',re.S)
def join(T):
    """neighbours under the same guard share one again"""
    out=[]; last=None
    for t in T:
        g=G.match(t); g=g if g and plain(g[3]) else None
        if g and last and last[2].split('//')[0].strip()==g[2].split('//')[0].strip():
            out[-1]=out[-1].rstrip('\n')[:-len(last[4])]+'\n'+g[3]+'\n'+last[4]
            last=G.match(out[-1]) or None; continue
        out.append(t)
        if t.strip(): last=g
    return '\n'.join(out)
def retail():
    D={}
    for l in open('config/coverage_all.txt'):
        q=l.split(None,3)
        if len(q)<4 or q[2]=='LIB': continue
        for s in q[3].split():
            m=re.match(r'\?\?([01])(\w+)@@',s)
            if m: D.setdefault(m[2]+'::'+('~' if m[1]=='1' else '')+m[2],[]).append(int(q[0],16)); continue
            m=re.match(r'\?(\w+)@(\w+)@@',s)
            if m: D.setdefault(m[2]+'::'+m[1],[]).append(int(q[0],16)); continue
            m=re.match(r'\?(\w+)@@Y',s)
            if m: D.setdefault(m[1],[]).append(int(q[0],16))
    return D
def sort(path,D):
    raw=open(path,encoding='latin1',newline='').read(); crlf='\r\n' in raw; C=chunks(raw.replace('\r\n','\n'))
    n={}; F=[]; last=None; head=[]; many=[c for c in C if c[4]>1]
    for k,name,text,sig,h in C:
        if k=='o': head.append(text); continue
        a=D.get(name); j=n.get(name,0); n[name]=j+1
        a=sorted(set(a),reverse=True)[min(j,len(set(a))-1)] if a else None
        F.append([a,name,text,sig])
    # a function without a place in retail stays behind the one before it
    G=[]
    for f in F:
        if f[0] is None and G: G[-1].append(f)
        else: G.append([f])
    G.sort(key=lambda g:-(g[0][0] or 1<<40)); F2=[f for g in G for f in g]
    body='\n'.join(f[2] for f in F2); P=[]
    pos={}
    for i,f in enumerate(F2):
        if '::' not in f[1]: pos.setdefault(f[1],(i,f[3]))
    for nm,(i,sig) in pos.items():
        if any(re.search(r'\b%s\b'%nm,g[2]) for g in F2[:i]): P.append(re.sub(r'\s+',' ',sig)+';')
    s='\n'.join(head)+('\n\n'+'\n'.join(P)+'\n' if P else '\n')+body
    s=re.sub(r'\n{4,}','\n\n\n',s).rstrip('\n')+'\n'
    moved=sum(x[1]!=y[1] for x,y in zip(F,F2))
    return (s.replace('\n','\r\n') if crlf else s),len(F),moved,len(P),sum(f[0] is None for f in F),many
def place(path,D,moved):
    """puts only the functions whose retail address is in moved behind the function that follows them in retail"""
    raw=open(path,encoding='latin1',newline='').read(); crlf='\r\n' in raw; C=[list(c) for c in chunks(raw.replace('\r\n','\n'))]
    n={}; A=[]; log=[]
    for c in C:
        if c[0]!='f' or c[1] not in D: A.append(None); continue
        a=sorted(set(D[c[1]]),reverse=True); j=n.get(c[1],0); n[c[1]]=j+1; A.append(a[min(j,len(a)-1)])
    items=[[a,c] for a,c in zip(A,C)]; M=sorted([x for x in items if x[0] in moved],key=lambda x:x[0],reverse=True)
    for m in M:
        items.remove(m)
        rest=[x for x in items if x[0] and x[0] not in moved or x in M and x[0] and x[0]>m[0]]
        up=[x for x in rest if x[0]>m[0]]; dn=[x for x in rest if x[0]<m[0]]
        if up: q=min(up,key=lambda x:x[0]); i=items.index(q)+1
        elif dn: q=max(dn,key=lambda x:x[0]); i=items.index(q)
        else: items.append(m); continue
        items.insert(i,m); log.append((m[1][1],q[1][1]))
    # helpers, tables and types go in front of their first user
    def defines(c):
        b=re.sub(r'/\*.*?\*/|//[^\n]*','',c[2],flags=re.S)
        if c[0]=='f': return [c[1]] if '::' not in c[1] else []
        if re.match(r'\s*(extern|#\s*include)',b): return []
        return re.findall(r'(?m)^\}\s*(\w+)\s*;',b)+re.findall(r'(?m)^(?:static |const )*[\w\*]+[ \t\*]+(\w+)\s*(?:\[[^\]]*\])*\s*=',b)
    for turn in range(4):
        again=False
        for x in list(items):
            i=items.index(x)
            for nm in defines(x[1]):
                r=re.compile(r'\b%s\b'%re.escape(nm))
                k=next((k for k in range(i) if items[k][0] in moved and r.search(re.sub(r'/\*.*?\*/|//[^\n]*','',items[k][1][2],flags=re.S))),None)
                if k is not None and not (x[0] and x[0] not in moved):
                    items.remove(x); items.insert(k,x); again=True; x[0]=-1; moved=set(moved)|{-1}; log.append((nm,'first use')); break
        if not again: break
    pro=[]
    for i,x in enumerate(items):    # a helper with a place of its own in retail gets a prototype
        if x[1][0]=='f' and '::' not in x[1][1] and x[0] and x[0] not in moved:
            r=re.compile(r'\b%s\s*\('%re.escape(x[1][1])); k=next((k for k in range(i) if r.search(re.sub(r'/\*.*?\*/|//[^\n]*','',items[k][1][2],flags=re.S))),None)
            if k is not None and items[k][0] in moved: pro.append((k,re.sub(r'\s+',' ',x[1][3])+';'))
    for k,p in sorted(pro,reverse=True):
        items[k][1][2]=re.sub(r'^((?:\s*#\s*if[^\n]*\n)?)',lambda m:m[1]+'\n'+p+'\n',items[k][1][2],count=1); log.append((p,'prototype'))
    s=join([x[1][2] for x in items])
    fs=[x[1] for x in items if x[1][0]=='f']; P=[]
    for i,f in enumerate(fs):
        if '::' not in f[1] and any(x[0] in moved and x[1] is f for x in M):
            if any(re.search(r'\b%s\b'%f[1],g[2]) for g in fs[:i]): P.append(f[1])
    miss=[a for a in moved if a not in A and a>0]
    return (s.replace('\n','\r\n') if crlf else s),log,P,miss
def move(path,orders):
    """orders: [(name, which, 'before' or 'after', name2, which2)]; which counts the definitions of that name in the file.
    Helpers and types without a place of their own follow the function that needs them."""
    raw=open(path,encoding='latin1',newline='').read(); crlf='\r\n' in raw; C=[list(c) for c in chunks(raw.replace('\r\n','\n'))]
    n={}; at={}
    for c in C:
        if c[0]=='f': j=n.get(c[1],0); n[c[1]]=j+1; at[c[1],j]=c
    log=[]; M=[]
    for a,i,w,b,j in orders:
        x,y=at.get((a,i)),at.get((b,j))
        if not x or not y: log.append('not found: %s %s'%(a if not x else '',b if not y else '')); continue
        k=next(z for z,c in enumerate(C) if c is x); C.pop(k); k=next(z for z,c in enumerate(C) if c is y); C.insert(k+(w=='after'),x); M.append(x)
    strip=lambda t:re.sub(r'/\*.*?\*/|//[^\n]*','',t,flags=re.S)
    for turn in range(4):
        again=False
        for x in list(C):
            i=next(z for z,c in enumerate(C) if c is x)
            if x[0]=='f' and '::' in x[1]: continue
            b=strip(x[2])
            if x[0]=='f': N=[x[1]]
            elif re.match(r'\s*(extern|#\s*include)',b): continue
            else: N=re.findall(r'(?m)^\}\s*(\w+)\s*;',b)+re.findall(r'(?m)^(?:static |const )*[\w\*]+[ \t\*]+(\w+)\s*(?:\[[^\]]*\])*\s*=',b)
            for nm in N:
                r=re.compile(r'\b%s\b'%re.escape(nm)); k=next((k for k in range(i) if any(C[k] is m for m in M) and r.search(strip(C[k][2]))),None)
                if k is None: continue
                if x[0]=='f' and 'INLINE' not in b.split('(')[0] and 'inline' not in b.split('(')[0]:
                    p=re.sub(r'\s+',' ',x[3])+';'
                    if p not in C[k][2]: C[k][2]=re.sub(r'^((?:\s*#\s*if[^\n]*\n)?)',lambda m:m[1]+'\n'+p+'\n',C[k][2],count=1); log.append('prototype '+nm)
                else: C.pop(i); C.insert(k,x); M.append(x); log.append('first use '+nm); again=True
                break
        if not again: break
    s=join([c[2] for c in C]); open(path,'w',encoding='latin1',newline='').write(s.replace('\n','\r\n') if crlf else s)
    return log
if __name__=='__main__':
    D=retail()
    if '-m' in sys.argv:    # defsort.py -m <output of moves.py> [object names]
        i=sys.argv.index('-m'); W=[x.lower() for x in sys.argv[i+2:] if x!='-w']; by={}
        for l in open(sys.argv[i+1]).read().splitlines()[1:]:
            q=l.split()
            if q[0].endswith('.obj') and (not W or q[0][:-4].lower() in W): by.setdefault(q[0][:-4].lower(),[]).append(int(q[1],16))
        files={os.path.splitext(f)[0].lower():os.path.join(d,f).replace('\\','/') for d,_,fn in os.walk('src') for f in fn if f.endswith('.cpp')}
        for o,v in sorted(by.items()):
            s,log,P,miss=place(files[o],D,set(v))
            print(files[o],len(log),'moved; prototype needed?',P,'; not found:',['%08x'%m for m in miss])
            if '-w' in sys.argv: open(files[o],'w',encoding='latin1',newline='').write(s)
        sys.exit()
    for p in [x for x in sys.argv[1:] if x!='-w']:
        s,n,m,k,u,many=sort(p,D)
        print('%-36s %3d functions, %3d at another place, %d prototypes, %d without address, %d blocks with several functions'%(p,n,m,k,u,len(many)))
        if '-w' in sys.argv: open(p,'w',encoding='latin1',newline='').write(s)
