import sys,numpy as np
from PIL import Image
exec(open('sk.py').read().split("w=sys.argv[1]")[0])
w=sys.argv[1]
if w=='C':
    F=np.load('b.npy',mmap_mode='r');z=np.load('C.npz');p=z['p'][80:700];P={i:p[i-80]-p.min(0) for i in range(80,700)}
    def sc(r,d):
        S=np.zeros((1500,2048,3),np.float32);N=np.zeros((1500,2048),np.float32);Q=N.copy();ids=range(150,420,14);X=np.arange(416)
        for i in ids:
            f=np.asarray(F[i]).astype(np.float32);k=night(f);x=X+int(round((i-150)*d))+200;y=int(round(P[i][1]*r));S[y:y+240,x[0]:x[0]+416]+=f*k[...,None];Q[y:y+240,x[0]:x[0]+416]+=(f*f).sum(2)*k;N[y:y+240,x[0]:x[0]+416]+=k
        g=N>2;return round(float((Q[g]-(S[g]**2).sum(1)/N[g]).sum()/N[g].sum()),1)
    print('C',sorted((sc(r,d),round(float(r),2),d) for r in(0,.1,.2,.25,.3,.4,.5,.6,.75,1) for d in(0,.5))[:5])
if w=='D':
    F=np.load('c.npy',mmap_mode='r');z=np.load('D.npz');q=z['p']-z['p'].min(0);a=int(z['a']);W=900;S=np.zeros((240,W,3),np.float32);N=np.zeros((240,W),np.float32)
    for i in range(24,190):
        if i>125:break
        p=q[min(i,109)-a];f=np.asarray(F[i]).astype(np.float32);k=night(f);x=int(round(p[0]*.5+(i-24)*.5));S[:,x:x+416]+=f*k[...,None];N[:,x:x+416]+=k
    m=S/np.maximum(N,1)[...,None];g=N>0;np.savez('night.npz',m=m,n=N)
    for per in(256,384,432,448,480,512,528,640):
        o=g[:,per:]&g[:,:-per];print(per,int(o.sum()),round(float(np.abs(m[:,per:]-m[:,:-per]).sum(2)[o].mean()) if o.sum() else -1,1),end=' | ')
    Image.fromarray(np.where(g[...,None],m,(255,0,255)).astype(np.uint8)).resize((1800,480),0).save('zz.png')
if w=='B':
    F=np.load('a.npy',mmap_mode='r');z=np.load('A.npz');p=z['p'][912:1320];p=p-p.min(0);W=1700;S=np.zeros((240,W,3),np.float32);N=np.zeros((240,W),np.float32)
    for i in range(915,1320):
        f=np.asarray(F[i]).astype(np.float32);k=day(f);x=int(round(p[i-912][0]*.5+(i-912)*.5));S[:,x:x+416]+=f*k[...,None];N[:,x:x+416]+=k
    m=S/np.maximum(N,1)[...,None];g=N>0;np.savez('day.npz',m=m,n=N);print('B width',np.nonzero(g.any(0))[0].max())
    for per in(256,384,432,448,480,512,528,640):
        o=g[:,per:]&g[:,:-per];print(per,round(float(np.abs(m[:,per:]-m[:,:-per]).sum(2)[o].mean()),1),end=' | ')
    Image.fromarray(np.where(g[...,None],m,(255,0,255)).astype(np.uint8)).save('zz3.png')
