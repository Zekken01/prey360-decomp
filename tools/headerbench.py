"""Test changes of headers or sources in whole-program links, several at once, recompiling only the objects that need it.

Usage: python tools/headerbench.py -init [-j n]        makes n working copies in build/bw (about 170 MB each)
       python tools/headerbench.py <module> [-j n] [variant names ...]
The module (in build/) has V = [(name, {file: [(old text, new text), ...]}, [mangled name parts or .cpp files]), ...]: for a changed
inline function give the start of its mangled name, and every object that mentions it is compiled again.
Prints the open functions won, lost and changed against build/real.txt, so run it after a full build of the same source.
Needs the helpers build/rem.py and build/cmpl.py, as tools/bench.py does.
"""
import sys,os,subprocess,importlib,time,shutil,re,threading,queue
sys.path.insert(0,'build')
R=os.getcwd(); X=os.path.dirname(R); os.environ.update(PREY360_XDK=X+'/xdk2732/xdk/XDK',PYLIB=X+'/pylib',PYTHONPATH=X+'/pylib'); B=os.path.join(R,"build","bw"); a=sys.argv
def opt(f,d): return a[a.index(f)+1] if f in a else d
J=int(opt('-j','3'))
def init():
    for k in range(J):
        d=os.path.join(B,str(k)); shutil.rmtree(d,ignore_errors=True); os.makedirs(d+'/build/link')
        for x in ('src','tools','config'): shutil.copytree(x,d+'/'+x)
        os.makedirs(d+'/orig'); os.link('orig/default.pe',d+'/orig/default.pe')
        shutil.copytree('build/obj',d+'/build/obj'); shutil.copytree('build/xdksamples',d+'/build/xdksamples')
        for f in os.listdir('build'):
            if f.endswith('.py'): shutil.copy('build/'+f,d+'/build/'+f)
        if os.path.exists('build/real.txt'): pass
    print('copies ready',flush=True)
LINK='''import sys,os; sys.path.insert(0,'tools'); import match
o=[os.path.join(d,f) for d,_,fn in os.walk('build/obj') for f in fn if f.endswith('.obj')]; o.sort(key=match.link_key); match._link_ref('all_ref',o)'''
def py(d,*x): return subprocess.run([sys.executable,*x],cwd=d,capture_output=True,text=True,encoding='latin1')
def score(d):
    open(d+'/build/rem.txt','w').write(py(d,'build/rem.py','build/link/all_ref').stdout)
    r=py(d,'tools/real.py','build/rem.txt','build/link/all_ref')
    return {l.split()[-1]:l.split() for l in open(d+'/build/real.txt')}
SRC={}
def sources():
    for f in ('idlib','game','engine'):
        for l in open('config/files_%s.txt'%f):
            l=l.strip()
            if l:
                r=l[4:] if l.startswith('src/') else l[6:] if l.startswith('build/') else l
                SRC[os.path.normcase(os.path.normpath(os.path.splitext(r)[0]))]=l
OB={}
def objs():
    for d,_,fn in os.walk('build/obj'):
        for f in fn:
            if f.endswith('.obj'): p=os.path.join(d,f); OB[os.path.relpath(p,'build/obj')]=open(p,'rb').read()
def one(k,name,ed,syms):
    d=os.path.join(B,str(k)); keep={}; t0=time.time(); hit=[]
    try:
        for p,L in ed.items():
            keep[p]=open(d+'/'+p,'rb').read(); s=keep[p].decode('latin1'); crlf='\r\n' in s; s=s.replace('\r\n','\n')
            for o,n in L:
                if s.count(o)!=1: return name,'TEXT %s %d %r'%(p,s.count(o),o[:60]),None
                s=s.replace(o,n)
            open(d+'/'+p,'wb').write((s.replace('\n','\r\n') if crlf else s).encode('latin1'))
        cpp=[p for p in ed if p.endswith('.cpp')]
        hit=[o for o,b in OB.items() if any(x.encode() in b for x in syms if not x.endswith('.cpp'))]
        F=sorted({SRC[os.path.normcase(os.path.splitext(o)[0])] for o in hit}|set(cpp)|{x for x in syms if x.endswith('.cpp')})
        r=py(d,'tools/cc.py',*F)
        if 'FAIL' in r.stdout or r.returncode: return name,'COMPILE '+' / '.join(l for l in r.stdout.splitlines() if not l.startswith('OK') and 'C4805' not in l)[:300]+r.stderr[-200:],None
        t1=time.time()
        for e in ('pe','map','exe'):
            if os.path.exists(d+'/build/link/all_ref.'+e): os.remove(d+'/build/link/all_ref.'+e)
        r=py(d,'-c',LINK)
        if not os.path.exists(d+'/build/link/all_ref.pe'): return name,'LINK '+(r.stdout+r.stderr)[-300:],None
        return name,'%d files, %d+%d s'%(len(F),t1-t0,time.time()-t1),score(d)
    finally:
        for p,b in keep.items(): open(d+'/'+p,'wb').write(b)
        for x in ({os.path.splitext(f[4:])[0].replace('/','\\')+'.obj' for f in locals().get('F',[]) if f.startswith('src/')}):
            m=next((o for o in OB if os.path.normcase(o)==os.path.normcase(x)),None)
            if m: open(d+'/build/obj/'+m,'wb').write(OB[m])
def go(V):
    sources(); objs(); base={l.split()[-1]:l.split() for l in open('build/real.txt')}; q=queue.Queue(); lk=threading.Lock()
    for v in V: q.put(v)
    def w(k):
        while 1:
            try: v=q.get_nowait()
            except queue.Empty: return
            try: n,m,r=one(k,*v)
            except Exception as x: n,m,r=v[0],repr(x)[:300],None
            with lk:
                if r is None: print('==',n,m,flush=True); continue
                won=[s for s in base if s not in r]; lost=[s for s in r if s not in base]; ch=[s for s in r if s in base and r[s][:2]!=base[s][:2]]
                print('== %s: %d open, won %d lost %d (%s)'%(n,len(r),len(won),len(lost),m))
                for s in won: print('   won  ',s[:80])
                for s in lost[:6]: print('   lost ',r[s][0],r[s][1],s[:80])
                for s in ch: print('    '+base[s][0]+'+'+base[s][1],'->',r[s][0]+'+'+r[s][1],s[:70])
                sys.stdout.flush()
    T=[threading.Thread(target=w,args=(k,)) for k in range(J)]
    for t in T: t.start()
    for t in T: t.join()
    print('bench done')
if __name__=='__main__':
    if '-init' in a: init()
    else:
        m=importlib.import_module(a[1]); z=[x for x in a[2:] if x not in ('-j',opt('-j',''))]
        go([v for v in m.V if not z or v[0] in z])
