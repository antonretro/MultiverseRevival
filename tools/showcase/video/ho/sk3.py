import sys,numpy as np
from PIL import Image
exec(open('sk.py').read().split("w=sys.argv[1]")[0])
F=np.load('b.npy',mmap_mode='r');z=np.load('C.npz');p=z['p'][80:700];P={i:p[i-80]-p.min(0) for i in range(80,700)};X=np.arange(416)
def acc(ids,d):
    S=np.zeros((1270,256,3),np.float32);N=np.zeros((1270,256),np.float32);Q=N.copy()
    for i in ids:
        f=np.asarray(F[i]).astype(np.float32);k=night(f);x=(X+int(round(i*d)))%256;y=P[i][1]
        for a,b in((0,256),(256,416)):
            S[y:y+240][:,x[a:b]]+=(f*k[...,None])[:,a:b];Q[y:y+240][:,x[a:b]]+=((f*f).sum(2)*k)[:,a:b];N[y:y+240][:,x[a:b]]+=k[:,a:b]
    return S,N,Q
B=[]
for d in np.arange(.40,.60,.01):
    S,N,Q=acc(range(150,690,22),d);g=N>2;B.append((round(float((Q[g]-(S[g]**2).sum(1)/N[g]).sum()/N[g].sum()),1),round(float(d),3)))
print(sorted(B)[:5]);d=sorted(B)[0][1]
S,N,Q=acc(range(82,700,5),d);m=S/np.maximum(N,1)[...,None];g=N>0;np.savez('nightC.npz',m=m,n=N,d=d)
for per in(192,208,216,224,240,256,272,288,320,384,432,448,512):
    o=g[per:]&g[:-per];print(per,int(o.sum()),round(float(np.abs(m[per:]-m[:-per]).sum(2)[o].mean()),1),end=' | ')
a=np.where(g[...,None],m,(255,0,255)).astype(np.uint8);W=Image.new('RGB',(1040,640));[W.paste(Image.fromarray(a[k*640:(k+1)*640]),(k*270,0)) for k in range(2)];W.save('zz.png')
