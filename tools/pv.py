# pv.py: parallel variants. run(srcs, companions, [(sym,va)], [(name, {file:[(old,new)]} or [(old,new)])], jobs=4, show=0, export=False, keep=None)
# srcs: files compiled for every variant (first = default file for a plain list); each worker has its own hard-linked source tree.
import glob,sys,os,shutil,threading,struct,difflib,time
sys.path.insert(0,'tools'); os.environ['MSYS2_ARG_CONV_EXCL']='*'
from concurrent.futures import ThreadPoolExecutor
import cc,xdk,pe
from near2 import norm,R,dis,map_functions
ROOT=os.path.abspath('.')
REF=False   # True: the link model of retail (needs all sources as companions)
SZ={l.split(None,3)[0]:int(l.split(None,3)[1]) for l in open('config/coverage_all.txt')}
def snap(p):
    """an object from build/objsnap, the copy that a full build makes behind its compile step, unless build/obj has a newer one that is
    complete: a full build that runs at the same time deletes and rewrites build/obj"""
    q=p.replace(os.sep+'obj'+os.sep,os.sep+'objsnap'+os.sep)
    if not os.path.exists(q): return p
    try: return p if os.path.getmtime(p)>os.path.getmtime(q)+1 and time.time()-os.path.getmtime(p)>60 and not os.path.exists('build/compiling') else q
    except OSError: return q
def tree(d):
    if os.path.exists(d+'/src'): shutil.rmtree(d+'/src')
    shutil.copytree('src',d+'/src',copy_function=os.link)
def diff(I,f,s,va,show,out):
    if s not in f: return 'missing'
    a,n=f[s]; c,x=norm(I,a,n); d,y=norm(R,int(va,16),SZ.get(va,n))
    while x and x[-1]==b'\0\0\0\0': x.pop()
    while y and y[-1]==b'\0\0\0\0': y.pop()
    k=q=0
    for t,i,j,p,r in difflib.SequenceMatcher(None,x,y,False).get_opcodes():
        if t=='equal': continue
        k+=max(j-i,r-p)
        for z in range(max(j-i,r-p)):
            q+=1
            if q<=show: out.append('     %05x|%08x %-36s| %s'%(4*(i+z),int(va,16)+4*(p+z),dis(c[4*(i+z):4*(i+z)+4],0) if i+z<j else '',dis(d[4*(p+z):4*(p+z)+4],0) if p+z<r else ''))
    return '%d(%d/%d)'%(k,len(x),len(y))
HJOBS=4   # compiles at once per variant when a header changes
def run(srcs,comps,syms,variants,jobs=4,show=0,export=False,keep=None,extra=(),quiet=False,full=False):
    RES=[]
    if isinstance(srcs,str): srcs=srcs.split(',')
    comps=[c for c in comps.split(',') if c and c!='-' and c not in srcs]
    base='build/pv%d'%os.getpid(); loc=threading.local(); cnt=[0]; L=threading.Lock(); res={}
    def one(v):
        name,subs=v
        if not isinstance(subs,dict): subs={srcs[0]:subs}
        if not hasattr(loc,'d'):
            with L: cnt[0]+=1; loc.d=base+'/w%d'%cnt[0]
            os.makedirs(loc.d); tree(loc.d)
            for g in glob.glob('build/xdksamples/*'):   # the XDK samples Venom changed, made by tools/xdksamples.py
                os.makedirs(loc.d+'/build/xdksamples',exist_ok=True); os.link(g,loc.d+'/'+g.replace('\\','/'))
        d=loc.d; new={}
        for f,ss in subs.items():
            raw=open(f,'rb').read().decode('latin1'); crlf='\r\n' in raw; t=raw.replace('\r\n','\n')
            for a,b in ss:
                if t.count(a)!=1: return name,'SKIP %d %r'%(t.count(a),a[:50]),[]
                t=t.replace(a,b)
            new[f]=(t.replace('\n','\r\n') if crlf else t).encode('latin1')
        try:
            for f,b in new.items():
                os.remove(d+'/'+f); open(d+'/'+f,'wb').write(b)
            objs=[]
            # an inline function comes from the first object of the link that has it: a changed header needs all of them
            hdr=any(f.endswith('.h') for f in subs); todo=srcs+[c for c in comps if not c.endswith('.obj')] if hdr else srcs
            def comp(s):
                o=os.path.abspath(d+'/'+s.replace('/','_')+'.obj')
                fl=[x.replace(ROOT+os.sep+'src',os.path.abspath(d+'/src')) for x in cc.FLAGS]
                fl+=[] if any(f.endswith('.h') for f in subs) else cc.pch_flags(s,'src/idLib' in s)
                rc,txt=xdk.run('cl',fl+(['/D__IDLIB__'] if 'src/idLib' in s else [])+['/Fo'+o,os.path.abspath(d+'/'+s)],cwd=ROOT,timeout=600)
                if rc: return 'ERR '+' / '.join([l for l in txt.split('\n') if 'error' in l][:2])[-260:]
                return o
            if len(todo)>3:
                with ThreadPoolExecutor(HJOBS) as cx: objs=list(cx.map(comp,todo))
            else: objs=[comp(s) for s in todo]
            bad=[o for o in objs if o.startswith('ERR ')]
            if bad: return name,bad[0],[]
            pairs=[(cc.obj_path(s),o) for s,o in zip(todo,objs)]+[(p,snap(p)) for p in ((os.path.abspath(c) if c.endswith('.obj') else cc.obj_path(c)) for c in comps if c not in todo)]
            if REF or export:   # retail's link order: the data addresses depend on it
                from match import link_key
                pairs.sort(key=lambda x:link_key(x[0]))
            rsp=os.path.abspath(d+'/t.rsp'); open(rsp,'w').write('\n'.join('"%s"'%o for _,o in pairs))
            for e in ('pe','exe','map'):
                if os.path.exists(d+'/t.'+e): os.remove(d+'/t.'+e)
            _,txt=xdk.run('link',['/nologo','/LTCG','/NODEFAULTLIB','/FORCE:UNRESOLVED','/OPT:NOICF','/IGNORE:4006,4088,4102,4197']+(['/ENTRY:main','/OPT:REF']+__import__('match').library_args() if REF else ['/NOENTRY','/DLL','/OPT:REF' if export else '/OPT:NOREF'])+(['/EXPORT:'+s for s in (export if isinstance(export,(list,tuple)) else [x for x,_ in syms])] if export else [])+list(extra)+['/OUT:t.exe','/MAP:t.map','@'+rsp],cwd=os.path.abspath(d),timeout=1800)
            if not os.path.exists(d+'/t.pe'): return name,'LINK '+txt[-200:],[]
            I=pe.Image(d+'/t.pe'); f={s:(a,z) for a,z,s in map_functions(open(d+'/t.map',encoding='latin1').read(),I)}
            out=[]; r=[]
            for s,va in syms:
                if show: out.append('   -- '+s[:80])
                r.append(diff(I,f,s,va,show,out))
            if name=='base' or len(variants)==1:
                shutil.copy(d+'/t.pe',base+'.pe'); shutil.copy(d+'/t.map',base+'.map')
            return name,' '.join(r),out
        finally:
            for f in new:
                os.remove(d+'/'+f); os.link(f,d+'/'+f)
    try:
        with ThreadPoolExecutor(jobs) as ex:
            for name,r,out in ex.map(one,variants):
                RES.append((name,r,out[-1].strip() if out else '') if full else (name,r))
                if quiet: continue
                print('%-14s %s'%(name,r)); print('\n'.join(out)) if out else None; sys.stdout.flush()
    finally:
        shutil.rmtree(base,ignore_errors=True)
        for e in ('.pe','.map'):
            if os.path.exists(base+e): os.replace(base+e,'build/pvlast'+e)
    if keep:
        for name,subs in variants:
            if name==keep:
                if not isinstance(subs,dict): subs={srcs[0]:subs}
                for f,ss in subs.items():
                    raw=open(f,'rb').read().decode('latin1'); crlf='\r\n' in raw; t=raw.replace('\r\n','\n')
                    for a,b in ss: t=t.replace(a,b)
                    os.remove(f); open(f,'wb').write((t.replace('\n','\r\n') if crlf else t).encode('latin1'))
    return RES
