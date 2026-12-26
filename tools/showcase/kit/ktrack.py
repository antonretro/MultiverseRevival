"""ktrack.py <stage> <first> <last+1>: camera path of a stage. Splits itself into pieces that run four at a time, then joins them on their shared frames."""
import numpy as np,sys,subprocess,os
from scipy.ndimage import uniform_filter
from scipy.fft import rfft2,irfft2
R='C:/mvr_video/work/';S=(480,864);st=sys.argv[1];a0,a1=int(sys.argv[2]),int(sys.argv[3])
def caption(a):
    q=a[196:218,30:396];return int((q.min(2)>215).sum())>220
def run(a0,a1,out):
    F=np.load(R+st+'/f.npy',mmap_mode='r')
    def feat(i):
        a=np.asarray(F[i]);g=np.log(a.astype(np.float32).sum(2)+24);m=uniform_filter(g,13);s=np.sqrt(uniform_filter((g-m)**2,13)+.0006);h=np.clip((g-m)/s,-2.5,2.5)
        M=np.ones((240,426),np.float32);M[:20,:120]=0;M[:50,190:]=0;M[:44,:75]=0;M[:,:12]=0;M[:,410:]=0
        if caption(a):M[166:228,40:390]=0
        if st=='pa' and 86<=i<=120:M[36:118]=0
        if st=='ee':M[:,:110]=0;c=a.astype(int);M[(c[...,2]>c[...,0]+12)&(c[...,1]>95)&(c[...,2]<250)&(c[...,0]>60)]=0          # its sky and hills scroll slower
        return rfft2(h*M,S),rfft2(h*h*M,S),rfft2(M,S)
    T=[feat(i) for i in range(a0,a1)];E=[]
    for c in range(1,len(T)):
        for g in(1,2,4,8):
            if c<g:continue
            (A,A2,MA),(B,B2,MB)=T[c-g],T[c];cc=lambda u,v:irfft2(u*np.conj(v),S);n=cc(MA,MB);q=np.where(n>(4500 if st=='ee' else 9000),cc(A,B)/np.sqrt(np.maximum(cc(A2,MB)*cc(MA,B2),1)),-1)
            rx,ry=min(34*g+6,250),(0 if st=='ee' else min(34*g+6,150));rx=min(rx,12*g+6) if st=='ee' and a0>=472 else rx;Q=np.block([[q[-ry:,-rx:],q[-ry:,:rx+1]],[q[:ry+1,-rx:],q[:ry+1,:rx+1]]]) if ry else np.block([[q[:1,-rx:],q[:1,:rx+1]]]);
            if st=='ee' and a0>=520:sx=np.arange(-rx,rx+1);Q=np.where((sx>=-1)&(sx<=8*g+2),Q,-2)          # this half only scrolls forward
            y,x=np.unravel_index(Q.argmax(),Q.shape);E.append((c-g,c,x-rx,y-ry,Q[y,x]))
    E=np.array(E);n=len(T);w=np.where(E[:,4]>.25,E[:,4]**2,0);I,J=E[:,0].astype(int),E[:,1].astype(int);sol=[];r2=0;ww=w.copy()
    if st=='ee' and a0>=520:                                             # weak fallback: the steady scroll
        E=np.concatenate([E,[(c-1,c,6,0,.0) for c in range(1,n)]]);w=np.r_[w,np.full(n-1,.03)];I,J=E[:,0].astype(int),E[:,1].astype(int);ww=w.copy()
    for it in range(25):
        A=np.zeros((len(E)+1,n));k=np.arange(len(E));A[k,J]=ww;A[k,I]=-ww;A[-1,0]=1
        s=np.linalg.lstsq(A,np.r_[E[:,2:4]*ww[:,None],[[0,0]]],rcond=None)[0];r=np.abs(s[J]-s[I]-E[:,2:4]).max(1);ww=np.where(E[:,4]==0,w,w/(1+r**2))
    np.savez(out,p=np.round(s).astype(int),bad=np.array([int(j)+a0 for j,g,e in zip(J,J-I,r) if g==1 and e>1.5]),off=(r>1.5).mean())
if len(sys.argv)>4:run(a0,a1,sys.argv[4]);sys.exit()
C=[(a,min(a+96,a1)) for a in range(a0,a1-8,90)];tmp=[f'{R}{st}/t{k}.npz' for k in range(len(C))];pr=[]
for k,(a,b) in enumerate(C):
    if os.path.exists(tmp[k]):continue
    pr.append(subprocess.Popen([sys.executable,__file__,st,str(a),str(b),tmp[k]]))
    if len(pr)==4:[p.wait() for p in pr];pr=[]
[p.wait() for p in pr];P={};off=np.zeros(2,int)
for k,(a,b) in enumerate(C):
    with np.load(tmp[k]) as q:z={n:q[n] for n in q.files}
    h=z['p']
    if P:
        d=np.array([P[a+j]-h[j] for j in range(6) if a+j in P]);off=np.median(d,0).astype(int)
        if np.ptp(d,0).max()>1:print('  seam not firm at',a,d.tolist())
    if len(z['bad']) or z['off']>.08:print('  piece',a,b,'edges off %.0f%%'%(100*z['off']),'frames',z['bad'].tolist()[:14])
    for j,p in enumerate(h):P.setdefault(a+j,p+off)
    os.remove(tmp[k])
i=np.array(sorted(P));x=np.array([P[q] for q in i]);np.savez(f'{R}{st}/pos_{a0}.npz',i=i,x=x-x.min(0));print(st,a0,a1,'map size',np.ptp(x,0)+[426,240],[tuple(map(int,q)) for q in (x-x.min(0))[::40]])
