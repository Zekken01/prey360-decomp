"""Order of the Direct3D header's static functions in vxRenderDevice.obj, retail against ours, in seconds.

The compiler numbers a static function of a header where the file first mentions it, so their order shows which functions of the
file come first. [n] stands for n ordinary functions in between. In ours, copies that retail folded into others are listed too.
"""
import sys,subprocess,os,re; sys.path.insert(0,'tools')
F='src/venom/vxRenderDevice.cpp'
RET=[l.split()[3].split(':')[-1] for l in open('config/coverage_all.txt') if '82746598'<=l[:8]<='8274b710' and re.search(r'D3D(Device_|Tag)',l) and '(a copy)' not in l]
def order():
    e=dict(os.environ,MSYS2_ARG_CONV_EXCL='*')
    r=subprocess.run([sys.executable,'tools/minilink.py',F,'-','?FileExists@vxRenderDevice@@QAA_NPBD@Z','827466c0'],capture_output=True,text=True,env=e)
    o=[]
    try: m=open('build/mini/mini.map',encoding='latin1').read()
    except OSError: return ['no map '+r.stdout[-300:]+r.stderr[-300:]]
    for l in m.splitlines():
        q=l.split()
        if len(q)>4 and q[3]=='f': o.append((int(q[2],16),q[1]))
    return [s for _,s in sorted(set(o))]
def show(o):
    x=[]; n=0
    for s in o:
        if re.match(r'D3D(Device_|Tag)',s):
            if n: x.append('[%d]'%n); n=0
            x.append(s.replace('D3DDevice_','').replace('D3DTag','T').replace('SetSamplerState_','SS_').replace('ShaderConstant','SC').replace('_Inline',''))
        else: n+=1
    return ' '.join(x)
if __name__=='__main__':
    print('retail:',show(RET)); print('ours:  ',show(order()))
