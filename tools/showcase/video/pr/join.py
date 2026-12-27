import numpy as np
from scipy.fft import rfft2,irfft2
def off(A,B):
    """where B's camera is against A's"""
    M=np.ones((240,416),np.float32);M[8:42,8:70]=0;M[8:56,290:410]=0;M[8:44,188:232]=0
    def e(F):g=F.astype(np.float32).sum(2);d=np.abs(np.diff(g,axis=1,append=g[:,-1:]))+np.abs(np.diff(g,axis=0,append=g[-1:]));d=np.minimum(d,160)*M;return d-d.mean()
    a,b=e(A),e(B);C=irfft2(rfft2(a,(480,832))*np.conj(rfft2(b,(480,832))),(480,832));y,x=np.unravel_index(C.argmax(),C.shape);return (x if x<416 else x-832,y if y<240 else y-480)
a=np.load('a.npy',mmap_mode='r');b=np.load('b.npy',mmap_mode='r');c=np.load('c.npy',mmap_mode='r');za,zb,zc=(np.load(n+'.npz')['p'] for n in 'abc')
o1=off(np.asarray(a[599]),np.asarray(b[0]));o2=off(np.asarray(b[629]),np.asarray(c[0]));print(o1,o2)
P=np.concatenate([za[13:600]-za[599],zb[0:150]-zb[0]+o1]);P-=P.min(0);print('A',P.max(0),P[0],P[586],P[-1])
F=np.lib.format.open_memmap('fA.npy','w+',np.uint8,(737,240,416,3));F[:587]=a[13:600];F[587:]=b[0:150];np.savez('fA.npz',p=P,a=0,q=np.ones(len(P)),cut=[])
Q=np.concatenate([zb[165:630]-zb[629],zc[0:14]-zc[0]+o2]);Q-=Q.min(0);print('B',Q.max(0),Q[0],Q[-1])
G=np.lib.format.open_memmap('fB.npy','w+',np.uint8,(479,240,416,3));G[:465]=b[165:630];G[465:]=c[0:14];np.savez('fB.npz',p=Q,a=0,q=np.ones(len(Q)),cut=[])
print('dark',[i for i in range(0,1185,3) if np.asarray(c[i][::9,::9]).mean()<70][:80])
