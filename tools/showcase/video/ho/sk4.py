import sys,numpy as np
from PIL import Image
exec(open('sk.py').read().split("w=sys.argv[1]")[0])
X=np.arange(416);w=sys.argv[1]
if w=='n':F=np.load('b.npy',mmap_mode='r');z=np.load('C.npz');a,b=82,700;W=256;sky=night
else:F=np.load('a.npy',mmap_mode='r');z=np.load('A.npz');a,b=60,900;W=512;sky=lambda f:day(f)&((f[...,1]>f[...,0]+10)|((f[...,0]>225)&(f[...,0]<245)&(f[...,2]<185)))
p=z['p'];p=p[a-z['a']:b-z['a']];p=p-p.min(0);PER=448
def acc(ids,d,fold=1):
    h=PER if fold else 1800;S=np.zeros((h,W,3),np.float32);N=np.zeros((h,W),np.float32);Q=N.copy()
    for i in ids:
        f=np.asarray(F[i]).astype(np.float32);k=sky(f);x=(X+int(round(i*d)))%W;y=(np.arange(240)+p[i-a][1])%h;YY,XX=np.ix_(y,x)
        S[YY,XX]+=f*k[...,None];N[YY,XX]+=k;Q[YY,XX]+=(f*f).sum(2)*k   # the picture is at most 416 wide: with a 256 pattern the later columns win, that is enough
    return S,N,Q
B=[]
for d in np.arange(.30,.52,.02):
    S,N,Q=acc(range(a,b,(b-a)//40),d);g=N>2;B.append((round(float((Q[g]-(S[g]**2).sum(1)/N[g]).sum()/N[g].sum()),1),round(float(d),3)))
print(w,sorted(B)[:4]);d=sorted(B)[0][1]
S,N,Q=acc(range(a,b,3),d);m=S/np.maximum(N,1)[...,None];np.savez(f'sky_{w}.npz',m=m,n=N,d=d);Image.fromarray(np.where((N>0)[...,None],m,(255,0,255)).astype(np.uint8)).save(f'sky_{w}.png')
