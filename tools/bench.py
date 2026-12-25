"""Test header changes in full: compiles everything and links once as retail was, in a second working copy, in about 2.5 minutes.

Usage, from the second copy (its folder name ends in prey360-w2, with src, tools, config and build/xdksamples synced from this one):
    python tools/bench.py <module> [-b (measure the base first)] [names ...]
The module (in build/) has V = [(name, {file: [(old text, new text), ...]}), ...]. Prints the open functions won, lost and changed.
Needs the helpers build/rem.py and build/cmpl.py. A wrong form of a widely used function loses a hundred matches at once.
"""
import sys,os,subprocess,importlib,time,shutil
sys.path.insert(0,'build'); sys.path.insert(0,'tools')
assert os.getcwd().replace('\\','/').endswith('prey360-w2')
import match
m=importlib.import_module(sys.argv[1]); want=sys.argv[2:]
def read(p): return open(p,'rb').read()
def build():
    F=[l.strip() for f in ('idlib','game','engine') for l in open('config/files_%s.txt'%f) if l.strip()]
    r=subprocess.run([sys.executable,'tools/cc.py']+F,capture_output=True,text=True); bad=[l for l in r.stdout.splitlines() if not l.startswith('OK') and 'C4805' not in l]
    if any('FAIL' in l for l in bad): return 'COMPILE '+' / '.join(bad)[:400]
    objs=[]
    for d,_,fn in os.walk('build/obj'): objs+=[os.path.join(d,f) for f in fn if f.endswith('.obj')]
    objs.sort(key=match.link_key)
    for e in ('pe','map','exe'):
        if os.path.exists('build/link/all_ref.'+e): os.remove('build/link/all_ref.'+e)
    match._link_ref('all_ref',objs)
    return '' if os.path.exists('build/link/all_ref.pe') else 'LINK'
def score():
    open('build/rem.txt','w').write(subprocess.run([sys.executable,'build/rem.py','build/link/all_ref'],capture_output=True,text=True).stdout)
    subprocess.run([sys.executable,'tools/real.py','build/rem.txt','build/link/all_ref'],capture_output=True,text=True)
    return {l.split()[-1]:l.split() for l in open('build/real.txt')}
base=None
if os.path.exists('build/bench_base.txt') and '-b' not in want: base={l.split()[-1]:l.split() for l in open('build/bench_base.txt')}
want=[w for w in want if w!='-b']
def run(name,ed):
    global base
    keep={p:read(p) for p in ed}; t0=time.time()
    try:
        for p,L in ed.items():
            s=keep[p].decode('latin1'); crlf='\r\n' in s; s=s.replace('\r\n','\n')
            for o,n in L: assert s.count(o)==1,(name,p,s.count(o),o[:80]); s=s.replace(o,n)
            open(p,'wb').write((s.replace('\n','\r\n') if crlf else s).encode('latin1'))
        e=build()
        if e: print('==',name,e,flush=True); return
        r=score()
    finally:
        for p,b in keep.items(): open(p,'wb').write(b)
    if base is None: base=r; shutil.copy('build/real.txt','build/bench_base.txt')
    won=[s for s in base if s not in r]; lost=[s for s in r if s not in base]; ch=[s for s in r if s in base and r[s][:2]!=base[s][:2]]
    print('== %s: %d open, won %d lost %d, %d s'%(name,len(r),len(won),len(lost),time.time()-t0))
    for s in won: print('   won  ',s[:80])
    for s in lost[:12]: print('   lost ',r[s][0],r[s][1],s[:80])
    for s in ch: print('   ',base[s][0]+'+'+base[s][1],'->',r[s][0]+'+'+r[s][1],s[:70])
    sys.stdout.flush()
if base is None: run('base',{})
for n,e in m.V:
    if not want or n in want: run(n,e)
print('bench done')
