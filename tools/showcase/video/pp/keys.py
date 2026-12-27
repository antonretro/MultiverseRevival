import numpy as np
F=[np.load(f'pp/f{k}.npy',mmap_mode='r') for k in(0,1)]
P={}
for n in 'ABCDE':
    t=np.load(f'pp/m{n}.npz')
    for i,p in zip(t['i'].tolist(),t['p'].tolist()):P[i]=(n,int(p[0]),int(p[1]))
last=None
for i in range(48,2015,3):
    a=F[i//1080][i%1080][42:52,340:402].astype(int);k=int(((a[...,0]>170)&(a[...,1]<140)&(a[...,2]<140)).any(0).sum())
    if last is not None and abs(k-last)>=4:
        f=F[i//1080][i%1080].astype(int);s=(f[...,0]>195)&(f[...,1]>120)&(f[...,1]<205)&(f[...,2]>100)&(f[...,2]<180);s[:60]=False;y,x=np.nonzero(s);q=P.get(i)
        print(i,last,'->',k,q,'skin near',(round(float(np.median(x))),round(float(np.median(y)))) if len(x) else None,'tile',(round((q[1]+np.median(x))/16,1),round((q[2]+np.median(y))/16,1)) if q and len(x) else None)
    last=k
