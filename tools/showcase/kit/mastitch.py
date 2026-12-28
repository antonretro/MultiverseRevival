"""mastitch.py <room> ...: Mirrored Mansion's rooms joined into one picture each (camera runs both ways; every frame is laid on the map made so far, brightness doesn't matter)
-> yt/ma/map/<room>.png (median of all frames, HUD left out), <room>.npz (camera positions, how sure each pixel is)"""
import sys,numpy as np
from PIL import Image
from scipy.ndimage import uniform_filter
from scipy.fft import rfft2,irfft2
D='C:/mvr_video/yt/ma/'
R=dict(out=[('a',56,87)],h1=[('a',101,313)],hall=[('a',322,484)],h2=[('a',490,800),('b',0,16)],thw=[('b',34,84)],h2d=[('b',103,232)],brk=[('b',246,446)],h1d=[('b',463,701)],goal=[('b',714,749)])
S=(320,512)
def feat(a):
    g=np.log(a.astype(np.float32).sum(2)+20);m=uniform_filter(g,15);s=np.sqrt(uniform_filter((g-m)**2,15)+.002);return np.clip((g-m)/s,-2.5,2.5)
HM=np.ones((240,416),bool);HM[:28,:104]=0;HM[:58,:62]=0;HM[8:42,290:]=0
def go(n):
    fr=[(k,i) for k,a,b in R[n] for i in range(a,b)];Z={k:np.load(D+k+'.npy',mmap_mode='r') for k in 'ab'};H,W=1800,6400
    F=np.zeros((H,W),np.float32);C=np.zeros((H,W),np.float32);p=np.array([H//2-120,W//2-208]);v=np.zeros(2,int);P=[];q0=[]
    for t,(k,i) in enumerate(fr):
        a=np.asarray(Z[k][i])
        if a.max()<14:P.append(None);q0.append(0);continue
        h=feat(a)
        if t and C.any():
            g=p+np.clip(v,-24,24);y,x=g-40;m=F[y:y+320,x:x+496];c=C[y:y+320,x:x+496];q=np.where(c>0,m/np.maximum(c,1e-3),0);cm=(c>0).astype(np.float32);w=HM.astype(np.float32)
            pad=lambda z:np.pad(z,((0,S[0]-z.shape[0]),(0,S[1]-z.shape[1])));cc=lambda u,z:irfft2(rfft2(pad(u))*np.conj(rfft2(pad(z))),S)[:81,:81]
            num=cc(q,h*w);ov=cc(cm,w);r=np.where(ov>.35*HM.sum(),num/np.sqrt(np.maximum(cc(q*q,w)*cc(cm,h*h*w),1)),-1);yy,xx=np.unravel_index(r.argmax(),r.shape);s=float(r.max());q0.append(s)
            if s<.3:P.append(None);v=v*0;continue
            z=np.array([y+yy,x+xx]);v=z-p;p=z
        else:q0.append(1)
        P.append(tuple(p));f=1 if len([1 for u in P if u])<4 else .5+.5*(q0[-1]>.6);F[p[0]:p[0]+240,p[1]:p[1]+416]+=h*HM*f;C[p[0]:p[0]+240,p[1]:p[1]+416]+=HM*f
    ok=[j for j,u in enumerate(P) if u];Q=np.array([P[j] for j in ok]);o=Q.min(0);Q-=o;h,w=Q.max(0)+[240,416];X=np.stack([np.asarray(Z[fr[j][0]][fr[j][1]]) for j in ok])
    # brightness of each frame against the brightest ones: only frames near full light give colours
    br=np.zeros(len(ok));med=np.zeros((h,w,3),np.float32);n_=np.zeros((h,w),np.uint16);ref=None
    lit=np.array([np.percentile(x[60:],97) for x in X]).astype(float)
    use=lit>=(.8*np.percentile(lit,90) if n in('h1','h2','thw','h2d','h1d') else 0)
    gain=np.ones(len(ok))
    if n in('hall','out','brk','goal'):                                              # lightning: every frame's own gain, by neighbours that overlap
        for j in range(1,len(ok)):
            d=Q[j]-Q[j-1];y0,x0=np.maximum(d,0);y1,x1=np.minimum([240,416],np.array([240,416])+d);A=X[j-1][y0:y1,x0:x1].astype(np.float32);B=X[j][y0-d[0]:y1-d[0],x0-d[1]:x1-d[1]].astype(np.float32);k=(A.sum(2)>24)&HM[y0:y1,x0:x1]&(A.max(2)<250)&(B.max(2)<250)
            gain[j]=gain[j-1]*(np.median((B[k].sum(1)+3)/(A[k].sum(1)+3)) if k.sum()>800 else 1)
        if n in('brk','hall'):                                                      # only brick and wood: the sky flashes white on its own
            g=np.zeros(len(ok))
            for j,x in enumerate(X):
                z=x[60:].reshape(-1,3).astype(int);k=(z[:,0]*10>z[:,2]*14)&(z[:,0]>5)&(z[:,0]-z[:,1]>z[:,0]*.25);g[j]=np.percentile(z[k,0],80) if k.sum()>1500 else 0
            gain=np.maximum(g/np.percentile(g,97),.02)
            print(' '.join(f'{fr[ok[j]][1]}:{gain[j]:.2f}' for j in range(0,len(ok),4)))
        else:gain/=np.percentile(gain,95)
        use=gain>.75
    for y in range(0,h,60):
        for x in range(0,w,64):
            L=[j for j in range(len(ok)) if Q[j][0]<y+60 and Q[j][0]+240>y and Q[j][1]<x+64 and Q[j][1]+416>x]
            if not L:continue
            for lim in(use,np.ones(len(ok),bool)):
                T=np.full((len(L),60,64,3),np.nan,np.float32)
                for m,j in enumerate(L):
                    if not lim[j]:continue
                    a,b=y-Q[j][0],x-Q[j][1];ya,yb=max(a,0),min(a+60,240);xa,xb=max(b,0),min(b+64,416);s=X[j][ya:yb,xa:xb].astype(np.float32)/gain[j];s[~HM[ya:yb,xa:xb]]=np.nan;T[m,ya-a:yb-a,xa-b:xb-b]=s
                cnt=(~np.isnan(T[...,0])).sum(0);hh,ww=min(60,h-y),min(64,w-x);e=n_[y:y+hh,x:x+ww]==0;import warnings;warnings.simplefilter('ignore');z=np.nanmedian(T,0)[:hh,:ww];cz=cnt[:hh,:ww];g=e&(cz>0);med[y:y+hh,x:x+ww][g]=z[g];n_[y:y+hh,x:x+ww][g]=cz[g]
    Image.fromarray(np.clip(np.nan_to_num(med),0,255).round().astype(np.uint8)).save(D+f'map/{n}.png');np.savez(D+f'map/{n}.npz',pos=Q,fr=np.array([(ord(fr[j][0]),fr[j][1]) for j in ok]),n=n_,gain=gain,score=np.array([q0[j] for j in ok]))
    s=np.array([q0[j] for j in ok]);print(n,'map',w,'x',h,'frames',len(ok),'of',len(fr),'weakest',[(fr[ok[j]],round(float(s[j]),2)) for j in np.argsort(s)[:5]])
for n in sys.argv[1:]:go(n)
