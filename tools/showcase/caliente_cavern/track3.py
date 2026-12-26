"""dark cave camera: phase-free full search by FFT cross-correlation of local contrast; each frame against 1, 2, 4 and 8 frames back, least-squares path"""
import numpy as np,sys
from scipy.ndimage import uniform_filter
from scipy.fft import rfft2,irfft2
a0,a1=int(sys.argv[1]),int(sys.argv[2]);out=sys.argv[3]
F=np.load('C:/mvr_video/work/cc/f.npy',mmap_mode='r');S=(480,864)
def feat(i):
    a=np.asarray(F[i]);g=np.log(a.astype(np.float32).sum(2)+24);m=uniform_filter(g,13);s=np.sqrt(uniform_filter((g-m)**2,13)+.0006);h=np.clip((g-m)/s,-2.5,2.5)
    M=np.ones((240,426),np.float32);M[:44]=0;M[:,:12]=0;M[:,410:]=0;b=a.astype(int);M[(b[...,0]>150)&(b[...,1]<120)&(b[...,2]<60)]=0
    if i>=675 or i<76:M[168:226,60:360]=0
    return rfft2(h*M,S),rfft2(h*h*M,S),rfft2(M,S)
T=[feat(i) for i in range(a0,a1)]
def pair(p,c,R):
    """ncc of current against previous for every shift within R; shift = camera move"""
    A,A2,MA=T[p];B,B2,MB=T[c];cc=lambda u,v:irfft2(u*np.conj(v),S)
    n=cc(MA,MB);num=cc(A,B);d=np.sqrt(np.maximum(cc(A2,MB)*cc(MA,B2),1));q=np.where(n>9000,num/d,-1)
    ry,rx=min(R,150),min(R,250);Q=np.block([[q[-ry:,-rx:],q[-ry:,:rx+1]],[q[:ry+1,-rx:],q[:ry+1,:rx+1]]]);return Q,rx,ry
E=[]
for c in range(1,len(T)):
    for g in(1,2,4,8):
        if c-g<0:continue
        Q,rx,ry=pair(c-g,c,34*g+6);y,x=np.unravel_index(Q.argmax(),Q.shape);E.append((c-g,c,x-rx,y-ry,Q[y,x]))
E=np.array(E);n=len(T)
w=np.where(E[:,4]>.3,E[:,4]**2,0)
sol=[]
for k in(2,3):
    ww=w.copy()
    for it in range(25):
        A=np.zeros((len(E)+1,n));A[np.arange(len(E)),E[:,1].astype(int)]=ww;A[np.arange(len(E)),E[:,0].astype(int)]=-ww;A[-1,0]=1
        s=np.linalg.lstsq(A,np.r_[E[:,k]*ww,0],rcond=None)[0];r=np.abs(s[E[:,1].astype(int)]-s[E[:,0].astype(int)]-E[:,k]);ww=w/(1+r**2)
    sol.append(s);bad=(r>1.5)
    print('xy'[k-2],'edges off',int(bad.sum()),'of',len(E),'frames whose 1-step disagrees',[int(E[j,1])+a0 for j in np.nonzero(bad&(E[:,1]-E[:,0]==1))[0]][:20])
P=np.round(np.stack(sol,1)).astype(int);np.save(out,P);print(a0,[tuple(int(q) for q in p) for p in P[::8]])
