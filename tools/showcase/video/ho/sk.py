import sys,numpy as np;sys.path.insert(0,'C:/mvr_video/work')
H=np.ones((240,416),bool);H[:46]=0
night=lambda f:H&(f[...,2]>f[...,0]+38)&(f[...,2]>f[...,1]+20)&(f[...,0]<60)
day=lambda f:H&(f[...,0]>195)&(f[...,1]>195)&(f[...,2]>150)
def score(F,P,ids,sky,rx,ry,dr,W=512):
    S=np.zeros((1100,W,3),np.float32);N=np.zeros((1100,W),np.float32);Q=np.zeros((1100,W),np.float32);X=np.arange(416)
    for i in ids:
        f=np.asarray(F[i]).astype(np.float32);k=sky(f);x=(X+int(round(P[i][0]*rx+(i-ids[0])*dr)))%W;y=int(round(P[i][1]*ry))
        S[y:y+240][:,x]+=f*k[...,None];Q[y:y+240][:,x]+=(f*f).sum(2)*k;N[y:y+240][:,x]+=k
    g=N>2;return float((Q[g]-(S[g]**2).sum(1)/N[g]).sum()/N[g].sum())
w=sys.argv[1]
if w=='D':
    F=np.load('c.npy',mmap_mode='r');z=np.load('D.npz');P={i:z['p'][i-z['a']]-z['p'].min(0) for i in range(24,110)}
    print('D',sorted((round(score(F,P,range(24,110,3),night,r,0,d,2048),1),round(r,3),d) for r in np.arange(.4,.76,.05) for d in(-1,-.5,-.25,0,.25,.5,1))[:5])
if w=='S':  # one place, no camera movement: does the sky drift?
    F=np.load('c.npy',mmap_mode='r');P={i:(0,0) for i in range(300)};print('goal still',sorted((round(score(F,P,range(66,125,4),night,0,0,d,2048),1),d) for d in(-1,-.5,-.2,-.1,0,.1,.2,.5,1))[:4])
    F=np.load('b.npy',mmap_mode='r');P={i:(0,0) for i in range(1005)};mint=lambda f:H&(f.min(2)>170);print('bonus still',sorted((round(score(F,P,range(844,914,5),mint,0,0,d,2048),1),d) for d in(-1,-.5,-.2,-.1,0,.1,.2,.5,1))[:4])
if w=='C':
    F=np.load('b.npy',mmap_mode='r');z=np.load('C.npz');p=z['p'][80:700];P={i:p[i-80]-p.min(0) for i in range(80,700)}
    print('C',sorted((round(score(F,P,range(150,400,12),night,0,r,d,2048),1),round(r,2),d) for r in np.arange(.0,1.01,.1) for d in(-.2,0,.2))[:6])
if w=='B':
    F=np.load('a.npy',mmap_mode='r');z=np.load('A.npz');p=z['p'][912:1320];P={i:p[i-912]-p.min(0) for i in range(912,1320)}
    print('B',sorted((round(score(F,P,range(915,1320,14),day,r,0,d,2048),1),round(r,3),d) for r in np.arange(.4,.8,.05) for d in(-.5,-.2,0,.2,.5))[:5])
