"""rise2.py <map.npz> <base> <sand y> <c0> <c1> <x,y of a clean 32x16 wall cell>: what stands before a brick wall, height over time per column, fitted as a swing"""
import sys,numpy as np
from scipy.optimize import least_squares
z=np.load(sys.argv[1]);P,I,M=z['p'],z['i'],z['m'].astype(int);base,S,c0,c1=map(int,sys.argv[2:6]);bx,by=map(int,sys.argv[6].split(','));T=M[by*16:by*16+16,bx*16:bx*16+32];F={};C={}
for (i,(x,y)) in zip(I,P):
    q,r=divmod(int(i),330);q+=base
    if q not in F:F[q]=np.load(f'bb{q}.npy',mmap_mode='r')
    a,b=max(c0*16,x),min(c1*16,x+416)
    if b-a<16:continue
    f=np.asarray(F[q][r])[:,a-x:b-x].astype(int);w=T[(np.arange(S)-by*16)%16][:,(np.arange(a,b)-bx*16)%32];d=np.abs(f[:S]-w).max(2)>45
    for c in range(-(-a//16),b//16):
        s=d[:,c*16-a:c*16-a+16].mean(1)[::-1]>.35;g=n=0
        for t,v in enumerate(s):
            if v:n=t+1;g=0
            else:
                g+=1
                if g>5:break
        C.setdefault(c,[]).append((int(i),n))
for c in sorted(C):
    L=np.array(C[c]);h=L[:,1]
    if len(L)<15 or h.max()<20:continue
    lo,hi=np.percentile(h,4),np.percentile(h,92)
    if hi-lo<8:print(c,'still',int(np.median(h)));continue
    best=None
    for per in range(24,120,4):
        for ph in(0,1.6,3.1,4.7):
            u=least_squares(lambda p:p[0]+p[1]*np.cos(2*np.pi*L[:,0]/p[3]+p[2])-h,(np.median(h),(hi-lo)/2,ph,per),loss='soft_l1',f_scale=3,max_nfev=12)
            if best is None or u.cost<best[0]:best=(u.cost,u.x,np.median(np.abs(u.fun)))
    p=best[1];print(c,'frames',L[0,0],L[-1,0],'mid %.0f swing %.0f period %.1f s phase %.2f err %.1f'%(p[0],abs(p[1]),p[3]/15,(p[2]+(np.pi if p[1]<0 else 0))%(2*np.pi),best[2]),'|',*h[::max(1,len(h)//14)])
