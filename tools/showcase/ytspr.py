"""ytspr.py: where a sprite shows up in the video. masked squared difference by FFT, both ways round."""
import sys,numpy as np
from scipy.fft import rfft2,irfft2
from scipy import ndimage as nd
S=(300,480)
def cut(f,x0,y0,x1,y1,tol=60):
    """a sprite standing free in front of a smooth background: the background is flooded from the box's edge"""
    a=np.asarray(f)[y0:y1,x0:x1].astype(np.float32);e=np.concatenate([a[0],a[-1],a[:,0],a[:,-1]]);bg=[]
    for c in e:
        if not any(np.abs(c-b).sum()<30 for b in bg):bg.append(c)
    n=[(np.abs(e-b).sum(1)<30).mean() for b in bg];bg=[b for b,k in zip(bg,n) if k>.08];d=np.min([np.abs(a-b).sum(2) for b in bg],0)<tol;lb,_=nd.label(d);k=set(np.unique(np.concatenate([lb[0],lb[-1],lb[:,0],lb[:,-1]])))-{0};m=~np.isin(lb,list(k))
    l2,n2=nd.label(m,np.ones((3,3)));z=nd.sum(m,l2,range(1,n2+1));m=np.isin(l2,[i+1 for i,v in enumerate(z) if v>=max(6,.05*max(z))]);ys,xs=np.nonzero(m);return np.dstack([a,m*255.])[ys.min():ys.max()+1,xs.min():xs.max()+1]
class T:
    def __init__(s,p):
        m=(p[...,3]>127).astype(np.float32);s.p=p;s.h,s.w=m.shape;s.n=m.sum()*3;s.M=np.conj(rfft2(m,S));s.V=[np.conj(rfft2(p[...,c]*m,S)) for c in range(3)];s.c=float((p[...,:3]**2*m[...,None]).sum())
def find(f,ts,thr=26.):
    """[(template index, x, y, rms)], best first, no overlaps"""
    f=np.asarray(f).astype(np.float32);G=[rfft2(f[...,c],S) for c in range(3)];E=rfft2((f*f).sum(2),S);o=[]
    for k,t in enumerate(ts):
        e=irfft2(E*t.M-2*sum(g*v for g,v in zip(G,t.V)),S)+t.c;e=np.sqrt(np.maximum(e,0)/t.n)[:241-t.h,:417-t.w];mn=nd.minimum_filter(e,9)
        for y,x in zip(*np.nonzero((e==mn)&(e<thr))):o.append((float(e[y,x]),k,int(x),int(y)))
    o.sort();r=[]
    for e,k,x,y in o:
        if all(abs(x-q[1])>8 or abs(y-q[2])>8 for q in r):r.append((k,x,y,round(e,1)))
    return r
