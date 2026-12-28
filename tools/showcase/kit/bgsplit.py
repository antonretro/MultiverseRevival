"""bgsplit.py <frames,..> <map.npz> <out.npz> <r0> <r1> [period]: the far layer on its own, and which pixels of the map are foreground"""
import sys,numpy as np,time,warnings
warnings.simplefilter('ignore')
sys.path.insert(0,'C:/mvr_2/tools/showcase/video')
from trk import frames
T0=time.time();z=np.load(sys.argv[2]);P,I=z['p'],z['i'];M=z['m'].astype(np.int16);F=frames(sys.argv[1].split(','));L=np.cumsum([0]+[len(f) for f in F]);W=int(sys.argv[6]) if len(sys.argv)>6 else 512
get=lambda i:np.asarray(F[np.searchsorted(L,i,'right')-1][i-L[np.searchsorted(L,i,'right')-1]])
H=np.ones((240,416),bool);H[8:36,8:64]=0;H[8:56,290:410]=0;H[8:42,190:228]=0
d=np.r_[True,np.abs(np.diff(P[:,0]))>0];idx=np.flatnonzero(d);k=idx[np.linspace(0,len(idx)-1,min(70,len(idx))).astype(int)];A=np.stack([get(I[j]) for j in k]);X=P[k,0]
def stack(r,y0,y1,A,X):
    S=np.full((len(X),y1-y0,W,3),np.nan,np.float32)
    for t in range(len(X)):q=A[t][y0:y1].astype(np.float32);q[~H[y0:y1]]=np.nan;S[t][:,(np.arange(416)+int(np.floor(X[t]*r)))%W]=q
    return S
def score(r):S=stack(r,60,120,A[::2],X[::2]).mean(3);c=(~np.isnan(S)).sum(0);m=np.nanmedian(S,0);return float((np.nanmedian(np.abs(S-m),0)[c>6]<5).mean())
R=sorted(((score(r),r) for r in np.arange(float(sys.argv[4]),float(sys.argv[5])+1e-6,.0025)),reverse=True);r=R[0][1];print('ratio',[(round(a,3),round(b,4)) for a,b in R[:4]],'%.0f s'%(time.time()-T0))
B=np.concatenate([np.nanmedian(stack(r,y,y+40,A,X),0) for y in range(0,240,40)]);n=(~np.isnan(B[...,0]));B=np.nan_to_num(B)
hit=np.zeros(M.shape[:2],np.uint16);cnt=hit.copy()
for t in range(len(k)):
    f=A[t].astype(np.int16);b=B[:,(np.arange(416)+int(np.floor(X[t]*r)))%W];same=(np.abs(f-b).max(2)<26)&H;x,y=P[k[t]];y=max(0,y);h=min(240,M.shape[0]-y);hit[y:y+h,x:x+416]+=same[:h];cnt[y:y+h,x:x+416]+=H[:h]
np.savez_compressed(sys.argv[3],bg=B.astype(np.uint8),seen=n,back=hit/np.maximum(cnt,1),cnt=cnt,r=r);print('%.0f s'%(time.time()-T0))
from PIL import Image
fg=M.astype(np.uint8).copy();fg[(hit/np.maximum(cnt,1))>.5]=(255,0,255);Image.fromarray(fg).save(sys.argv[3][:-4]+'.png');Image.fromarray(B.astype(np.uint8)).save(sys.argv[3][:-4]+'_bg.png')
