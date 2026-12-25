# runs.py <file.cpp>: retail's order of that file's functions with the depth and place my source gives them ('*' where it falls out)
import sys; sys.path.insert(0,'tools')
from sourceplace import *
P,Q=passes(order()); R=retail()
for f in sys.argv[1:]:
    print('==',f); r=list(dict.fromkeys(R[f])); keep=lis([P[k] for k in r])
    for i,k in enumerate(r):
        w=max(need[k],key=lambda x:P[x],default=None)
        print('%s %2d #%3d %-60s %s'%(' ' if i in keep else '*',Q[k],W[k][1],k[-60:] if ':' in k else k[:60],'%d %s'%(Q[w],w[:44]) if w else ''))
