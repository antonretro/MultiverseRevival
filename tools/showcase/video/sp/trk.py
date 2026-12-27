"""camera path from the one-bit frames (each step: best shift, by correlation), a break where the picture changes altogether"""
import sys,numpy as np
from scipy import fft as F
import concurrent.futures as cf
def load(k):return np.load(f'sp/v{k}.npz')
def run(k):
    B=np.unpackbits(load(k)['b'],axis=1).reshape(-1,240,416).astype(np.float32);B[:,:30]=0;X=B[:,30:]*2-1
    out=[];w=F.next_fast_len(416);h=F.next_fast_len(210);f=None;yy,xx=np.mgrid[:h,:w];dy=np.where(yy>h//2,yy-h,yy);dx=np.where(xx>w//2,xx-w,xx);far=(abs(dy)>24)|(abs(dx)>24)
    for i in range(len(X)):
        m=X[i].mean();g=F.rfft2(X[i]-m,(h,w));n=((X[i]-m)**2).sum()
        if f is not None:
            c=F.irfft2(f*np.conj(g),(h,w));c[far]=-1e9;j=int(c.argmax());y,x=divmod(j,w);out.append((-int(dx[y,x])*-1,int(dy[y,x]),float(c[y,x]/np.sqrt(n*pn+1))))
        f=g;pn=n
    return out
if __name__=='__main__':
    with cf.ProcessPoolExecutor(3) as ex:O=list(ex.map(run,range(3)))
    d=[];
    for k,o in enumerate(O):d+=([(0,0,0.)] if k==0 else [(0,0,.99)])+o
    d=np.array(d);np.save('sp/step.npy',d);p=np.cumsum(d[:,:2],0);br=[0]+[i for i in range(1,len(d)) if d[i,2]<.55]+[len(d)];S=[]
    for a,b in zip(br,br[1:]):
        if b-a>20:q=p[a:b];S.append((a,b,*(q.min(0)-q[0]).astype(int),*(q.max(0)-q[0]).astype(int)));print(S[-1],'corr',round(float(np.median(d[a+1:b,2])),3))
