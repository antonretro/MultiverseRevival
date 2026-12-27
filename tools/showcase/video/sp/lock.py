"""the walls stand on the 16-pixel grid: each frame's own wall edges say where the grid is, and the camera path follows that"""
import numpy as np
from scipy import ndimage as nd
from PIL import Image
d=np.load('sp/step.npy');p=np.cumsum(d[:,:2],0).astype(int);B=np.concatenate([np.load(f'sp/v{k}.npz')['b'] for k in range(3)]);C=np.concatenate([np.load(f'sp/v{k}.npz')['c'] for k in range(3)]);Q=p.astype(float).copy()
def fold(e,ax,off):
    """long straight edges, folded by 16"""
    r=nd.minimum_filter1d(e.astype(np.uint8),13,axis=ax).sum(ax);h=np.zeros(16)
    np.add.at(h,(np.arange(len(r))+1+off)%16,r);return h
for a,b in((48,2297),(2326,4711),(4737,4864),(4884,6288)):
    idx=np.arange(a,b,2);H=[np.zeros((len(idx),16)),np.zeros((len(idx),16))]
    for k,i in enumerate(idx):
        f=np.unpackbits(B[i]).reshape(240,416)[30:];H[0][k]=fold(f[:,1:]!=f[:,:-1],0,p[i,0]);H[1][k]=fold(f[1:]!=f[:-1],1,p[i,1]+30)
    for ax in(0,1):
        h=nd.uniform_filter1d(H[ax],25,axis=0);n=len(idx);cost=-h/(h.max(1,keepdims=True)+1e-6);D=np.zeros((n,16));T=np.zeros((n,16),int);D[0]=cost[0]
        dd=np.abs(np.arange(16)[:,None]-np.arange(16)[None]);dd=np.minimum(dd,16-dd)*1.5
        for k in range(1,n):s=D[k-1][None]+dd;T[k]=s.argmin(1);D[k]=cost[k]+s.min(1)
        q=np.zeros(n,int);q[-1]=D[-1].argmin()
        for k in range(n-1,0,-1):q[k-1]=T[k,q[k]]
        u=np.unwrap(q,period=16);print((a,b),'xy'[ax],'phase',q[0],'drift',[int(v-u[0]) for v in u[::max(1,n//12)]]);Q[a:b,ax]=p[a:b,ax]-np.interp(np.arange(a,b),idx,u).round()
np.save('sp/cam.npy',Q.round().astype(int));p=Q.round().astype(int)
for n,a,b in(('1',50,2295),('2',2328,4710),('2b',4738,4863),('3',4884,6287)):
    q=p[a:b];o=np.floor(q.min(0)/16).astype(int)*16;w,h=(q.max(0)-o)+(416,240);s=np.zeros((h,w),np.float32);c=s.copy();m=np.ones((240,416),bool);m[0:27,0:72]=0;m[0:30,286:416]=0;st=(d[:,2]>.5)
    for i in range(a,b,3):
        x,y=p[i]-o;f=np.unpackbits(B[i]).reshape(240,416)
        if f.mean()<.03:continue
        s[y:y+240,x:x+416]+=f*m;c[y:y+240,x:x+416]+=m
    r=s/np.maximum(c,1);np.savez_compressed(f'sp/m{n}.npz',r=r,c=c,o=o);print(n,w,h,o)
