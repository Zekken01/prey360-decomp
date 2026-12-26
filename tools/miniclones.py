"""Clones of one function in its small link, hundreds of candidates in seconds. A module for scripts, see tools/vectorclimb.py.

    from miniclones import *
    M = Mini('?BoundsForRotation')                 # files of the link from config/context.txt, or members=[...]
    codes = M.run([M.f.old, other definition, ...], extra={header: [(old, new)]})
    M.sr(code)       (structural, register) differences       M.show(code)     side by side with retail
    M.close()

A clone that does not compile is dropped and gives None. Confirm a find in a whole-program link (tools/variants.py).
"""
import sys,os,glob,shutil,threading,re,difflib
sys.path.insert(0,'tools'); sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import cloneclimb as CC, climb, context
from variants import *
from variants import _key,_regs,_based
from match import link_key
class Mini:
    def __init__(s,part,members=None,file=None):
        s.f=climb.Fn(next(l for l in open('config/open.txt') if part in l.split()[-1])); s.f.decl=CC.declaration(s.f)
        if members is None:
            l=next(l.split() for l in open('config/context.txt') if part in l.split()[0]); members=context.members(l[1],l[3],l[0])
        s.members=[m for m in members if m!=s.f.file]; v=int(s.f.va,16); s.B=code(pv.R,v,pv.SZ[s.f.va])
        while s.B and s.B[-1].startswith('.long'): s.B.pop()
        s.base='build/mini%d'%os.getpid(); s.loc=threading.local(); s.n=0; s.L=threading.Lock()
    def dir(s):
        if not hasattr(s.loc,'d'):
            with s.L: s.n+=1; s.loc.d=s.base+'/w%d'%s.n
            os.makedirs(s.loc.d); pv.tree(s.loc.d)
        return s.loc.d
    def close(s): shutil.rmtree(s.base,ignore_errors=True)
    def run(s,texts,extra={},exe=None):
        live=list(range(len(texts)))
        for _ in range(60):
            s.loc.bad=None; R=s.run1([texts[i] for i in live],extra)
            if not s.loc.bad: break
            live=[x for k,x in enumerate(live) if k not in s.loc.bad]
            if not live: break
        out=[None]*len(texts)
        if live:
            for i,r in zip(live,R): out[i]=r
        return out
    def run1(s,texts,extra={}):
        d=s.dir(); f=s.f; txt={}; get=lambda x: txt[x] if x in txt else src(x)
        for h,ss in extra.items():
            t=get(h)
            for a,b in ss: assert t.count(a)==1,(h,a,t.count(a)); t=t.replace(a,b)
            txt[h]=t
        add=dl=''; S=[]
        for k,b in enumerate(texts):
            body,dd,sy=CC.clone(f,k,b); add+='\n'+body.rstrip('\n')+'\n'; dl+='\n'+dd.split('//')[0].rstrip() if dd else ''; S.append(sy)
        t=get(f.file); txt[f.file]=t.replace(f.old,f.old+'\n'+add,1)
        if f.decl: h,o=f.decl; t=get(h); txt[h]=t.replace(o,o+dl,1)
        heads=[x for x in txt if x.endswith('.h')]
        for x in txt: os.remove(d+'/'+x); open(d+'/'+x,'wb').write(txt[x].encode('latin1'))
        try:
            objs={}
            todo=[f.file]+(s.members if extra and any(h.endswith('.h') for h in extra) else [])
            for x in todo:
                o=os.path.abspath(d+'/'+x.replace('/','_')+'.obj'); fl=[y.replace(ROOT+os.sep+'src',os.path.abspath(d+'/src')) for y in pv.cc.FLAGS]
                if not heads: fl+=pv.cc.pch_flags(x,'src/idLib' in x)
                rc,tx=pv.xdk.run('cl',fl+(['/D__IDLIB__'] if 'src/idLib' in x else [])+['/Fo'+o,os.path.abspath(d+'/'+x)],cwd=ROOT,timeout=1200)
                if rc and x==f.file:
                    L=txt[x].split('\n'); bad=set()
                    for m in re.finditer(r'\((\d+)\) : (?:fatal )?error',tx):
                        z=next((z for z in range(min(int(m[1]),len(L))-1,-1,-1) if re.match(r'\w[^;]*_k\d{4}\s*\(',L[z])),None)
                        if z is not None: bad.add(int(re.search(r'_k(\d{4})',L[z])[1]))
                    if bad:
                        if not getattr(s,'told',0): s.told=1; print('dropped',len(bad),[l for l in tx.split('\n') if 'error' in l][0][-150:],flush=True)
                        s.loc.bad=bad; return [None]*len(texts)
                if rc: print('ERR',' / '.join([l for l in tx.split('\n') if 'error' in l][:4])[:900],flush=True); return [None]*len(texts)
                objs[x]=o
            pairs=[(pv.cc.obj_path(x),objs.get(x) or pv.snap(pv.cc.obj_path(x))) for x in [f.file]+s.members]; pairs.sort(key=lambda x:link_key(x[0]))
            open(d+'/t.rsp','w').write('\n'.join('"%s"'%o for _,o in pairs)+''.join('\n/EXPORT:'+x for x in [f.sym]+S))
            for e in ('pe','exe','map'):
                if os.path.exists(d+'/t.'+e): os.remove(d+'/t.'+e)
            _,tx=pv.xdk.run('link',['/nologo','/LTCG','/NODEFAULTLIB','/FORCE:UNRESOLVED','/IGNORE:4006,4088,4102,4197','/OPT:NOICF','/NOENTRY','/DLL','/OPT:REF','/OUT:t.exe','/MAP:t.map','@t.rsp'],cwd=os.path.abspath(d),timeout=5000)
            if not os.path.exists(d+'/t.pe'): print('LINK',tx[-300:]); return [None]*len(texts)
            I=pv.pe.Image(d+'/t.pe'); fs={n:(a,z) for a,z,n in pv.map_functions(open(d+'/t.map',encoding='latin1').read(),I)}
            out=[]
            for x in S:
                c=code(I,*fs[x]) if x in fs else None
                while c and (c[-1].startswith('.long') ): c.pop()
                out.append(c)
            return out
        finally:
            for x in txt: os.remove(d+'/'+x); os.link(x,d+'/'+x)
    def sr(s,A):
        if A is None: return (9999,9999)
        k=r=0; ba,bb=_based(A),_based(s.B)
        for op,i,j,p,q in difflib.SequenceMatcher(None,[_key(x) for x in A],[_key(x) for x in s.B],False).get_opcodes():
            if op=='equal': r+=sum(_regs(A[i+z])!=_regs(s.B[p+z]) or A[i+z]!=s.B[p+z] and not ba[i+z] and not bb[p+z] and A[i+z][0]!='b' for z in range(j-i))
            else: k+=max(j-i,q-p)
        return (k,r)
    def show(s,A,al=True):
        for op,i,j,p,q in difflib.SequenceMatcher(None,[_key(x) for x in A],[_key(x) for x in s.B],False).get_opcodes():
            for z in range(max(j-i,q-p)):
                x=A[i+z] if i+z<j else ''; y=s.B[p+z] if p+z<q else ''
                m='#' if op!='equal' else ' ' if _regs(x)==_regs(y) else '~'
                if al or m!=' ': print('%4d %-42s%s %4d %s'%(i+z,x,m,p+z,y))
