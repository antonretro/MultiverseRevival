"""mov.py: where the ornaments, red coins, flakes and Santa goombas are, frame by frame (map pixels)"""
import numpy as np
from scipy import ndimage as nd
F=[np.load(f'pp/f{k}.npy',mmap_mode='r') for k in(0,1)]
z=np.load('pp/trk.npz');print({k:z[k].shape for k in z.files})
def comps(m,lo,hi):
    lb,k=nd.label(m);s=nd.sum(m,lb,range(1,k+1));O=nd.find_objects(lb);return [(int(s[i]),O[i]) for i in range(k) if lo<=s[i]<=hi]
import sys
for n in 'ABCDE':
    t=np.load(f'pp/m{n}.npz');I=t['i'];p=t['p'];B={};red={}
    for i,(cx,cy) in zip(I.tolist(),np.asarray(p)[:,:2].tolist()):
        if i%5:continue
        a=F[i//1080][i%1080].astype(int);r,g,b=a[...,0],a[...,1],a[...,2]
        for c,m in(('g',(g>70)&(g>r*2.2)&(g>b*1.8)),('r',(r>105)&(g<r*.62)&(b<r*.45)&(r<235))):
            m=m.copy();m[:50]=False
            for s,(ys,xs) in comps(nd.binary_closing(m,np.ones((5,5))),380,1100):
                h,w=ys.stop-ys.start,xs.stop-xs.start
                if 26<=h<=34 and 26<=w<=34:B.setdefault((c,round((cx+(xs.start+xs.stop)/2)/16)),[]).append((i,round(cx+(xs.start+xs.stop)/2),round(cy+(ys.start+ys.stop)/2)))
        if n in 'AB' and i%2==0:pass
        m=(r>170)&(g<r*.62)&(b<r*.7);m[:52]=False
        for s,(ys,xs) in comps(m,25,130):
            h,w=ys.stop-ys.start,xs.stop-xs.start
            if 13<=h<=16 and w<=13:red.setdefault((round((cx+(xs.start+xs.stop)/2)/8),round((cy+(ys.start+ys.stop)/2)/8)),[]).append(i)
    print(n,'cam',p[0],p[-1])
    for k,v in sorted(B.items(),key=lambda q:q[0][1]):
        if len(v)>4:x=[q[1] for q in v];y=[q[2] for q in v];print('  ball',k,'n',len(v),'x',min(x),max(x),'y',min(y),max(y),'path',[(q[0]-v[0][0],q[1],q[2]) for q in v][::max(1,len(v)//9)])
    print('  red',[(k[0]/2,k[1]/2,len(v),v[0]) for k,v in red.items() if len(v)>1][:14])
