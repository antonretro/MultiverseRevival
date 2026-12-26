"""put each hall frame exactly on the 16 px grid: the plank wall repeats every 16 px and is on screen nearly everywhere"""
import numpy as np
from scipy.signal import fftconvolve
D='C:/mvr_video/work/cc/';F=np.load(D+'f.npy',mmap_mode='r');OX=5
A=np.load(D+'A.npz')['w'].astype(np.float32);T=np.median(np.stack([A[144:160,OX+k*16:OX+k*16+16] for k in(20,21,22,23)]),0);T=T.mean(0,keepdims=True)          # one plank, 16 px wide
def hist(f):
    f=f[44:].astype(np.float32);s=np.zeros((f.shape[0]-15,f.shape[1]-15));one=np.ones((16,16),np.float32)
    for c in range(3):
        t=np.repeat(T[...,c],16,0);t=t-t.mean();v=f[...,c];m=fftconvolve(v,one,'valid')/256
        s+=fftconvolve(v*v,one,'valid')/256-m*m-2*fftconvolve(v,t[::-1,::-1],'valid')/256+(t*t).mean()
    y,x=np.nonzero(s<150);return np.bincount(x%16,minlength=16)
for n in 'AB':
    z=np.load(D+n+'pos.npz');I,X=z['i'],z['x'].copy();off=[];cf=[]
    for i,p in zip(I,X[:,0]):
        h=hist(np.asarray(F[i]));q=np.array([h[(OX-p-d)%16] for d in range(-3,4)]);off.append(int(q.argmax())-3 if q.max()>60 and q.max()>1.5*np.sort(q)[-2] else 99);cf.append(int(q.max()))
    off=np.array(off);ok=off!=99;k=np.arange(len(off));o2=off.copy()
    for j in k[~ok]:o2[j]=off[k[ok][np.abs(k[ok]-j).argmin()]]
    med=np.array([int(np.median(o2[max(0,j-2):j+3])) for j in k]);X[:,0]+=med;np.savez(D+n+'snap.npz',i=I,x=X)
    ch=[(int(I[j]),int(X[j,0]),int(med[j])) for j in k if j==0 or med[j]!=med[j-1]];print(n,'no plank seen in',int((~ok).sum()),'of',len(k),'| frame, x, correction:',ch[:30])
