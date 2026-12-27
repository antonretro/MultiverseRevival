"""yttrack.py <frames.npy> <out.npz> <first> <last+1>: camera per frame, whole pixels, against the frame before it and 4 / 12 before it (no drift).
The hive's walls repeat every 16 px, so a step is only believed near the last speed."""
import sys,numpy as np
from scipy.fft import rfft2,irfft2
F=np.load(sys.argv[1],mmap_mode='r');o,a0,a1=sys.argv[2],int(sys.argv[3]),int(sys.argv[4]);S=(480,832)
M=np.ones((240,416),np.float32);M[8:42,8:70]=0;M[8:56,290:410]=0;M[8:44,188:232]=0;M[:,:3]=0;M[:,413:]=0
def ft(i):
    g=np.asarray(F[i]).astype(np.float32).sum(2);e=np.abs(np.diff(g,axis=1,append=g[:,-1:]))+np.abs(np.diff(g,axis=0,append=g[-1:]));e=np.minimum(e,160)
    e=(e-(e*M).sum()/M.sum())*M;return rfft2(e,S),(e*e).sum()
T={};P=[np.zeros(2,int)];Q=[1.];fm=rfft2(M,S);ov=irfft2(fm*np.conj(fm),S)
cut=[]
for i in range(a0,a1):
    T[i]=ft(i);T.pop(i-13,None)
    if i==a0:continue
    C=np.zeros(S,np.float32);w=0
    for g in(1,3,12):
        j=i-g
        if j<a0 or (cut and j<cut[-1]):continue
        c=irfft2(T[j][0]*np.conj(T[i][0]),S)/np.maximum(ov,20000)*M.sum()/np.sqrt(T[i][1]*T[j][1]+1);d=P[j-a0]-P[i-1-a0];C+=np.roll(c,(d[1],d[0]),(0,1));w+=1
    C/=w;v=P[-1]-P[-2] if len(P)>1 and not(cut and cut[-1]==i-1) else np.zeros(2,int);r=30;Z=np.roll(C,(r,r),(0,1))[:2*r+1,:2*r+1];yy,xx=np.mgrid[-r:r+1,-r:r+1];Z=Z-.0022*np.hypot(xx-v[0],yy-v[1]);y,x=np.unravel_index(Z.argmax(),Z.shape);q=C[(y-r)%480,(x-r)%832]
    if q<.12 and np.asarray(F[i][::9,::9]).astype(int).__sub__(np.asarray(F[i-1][::9,::9]).astype(int)).__abs__().mean()>18:cut.append(i);x=y=r
    P.append(P[-1]+[x-r,y-r]);Q.append(float(q))
P=np.array(P);np.savez(o,p=P,q=np.array(Q),cut=np.array(cut,int),a=a0);print(o,'cuts',cut,'range',P.min(0),P.max(0),'worst',np.round(np.sort(Q)[:6],2))
