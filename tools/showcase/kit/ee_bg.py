"""Emerging Emergency: the hills behind move slower than the stage: find by how much, stitch them, and cut the stage free of them"""
import sys;sys.path.insert(0,'C:/mvr_video/work/kit')
from kb import *
F=np.load(R+'ee/f.npy',mmap_mode='r')
def pos(f):
    with np.load(R+f) as z:return dict(zip(z['i'].tolist(),[int(np.ravel(v)[0]) for v in z['x']]))
P1,P2=pos('ee/pos_32.npz'),pos('ee/pos_472.npz')
def isbg(a):
    r,g,b=a[...,0].astype(int),a[...,1].astype(int),a[...,2].astype(int)
    lav=(abs(r-198)<22)&(abs(g-202)<22)&(b>205)&(b-r>12);teal=(g>=r+14)&(g>=b-2)&(g>95)&(b>r);return lav|teal
def stitch(P,ratio,off,W=1024,step=1,rng=None):
    n=np.zeros((240,W));m=np.zeros((240,W,3));v=np.zeros((240,W))
    for i in list(P)[::step]:
        x0=int(round(P[i]*ratio))+off;a=np.asarray(F[i])[:,6:420];q=isbg(a);q[:44,:112]=0;q[:44,320:]=0;c=(np.arange(6,420)+x0)%W
        A=a.astype(float)*q[...,None];n[:,c]+=q;m[:,c]+=A;v[:,c]+=(A**2).sum(2)
    k=np.maximum(n,1);mu=m/k[...,None];return n,mu,v/k-(mu**2).sum(2)
if __name__=='__main__':
    print(isbg(np.asarray(F[160])).mean(),len(P1),len(P2),min(P1.values()),max(P1.values()),min(P2.values()),max(P2.values()))
    for P,s in((P1,8),(P2,10)):
        L=[]
        for r in np.arange(.1,.91,.05):
            n,mu,v=stitch(P,r,0,W=4096,step=s);ok=n>2;L.append((round(float(v[ok].mean()),1),round(r,2)))
        print(sorted(L)[:4])
