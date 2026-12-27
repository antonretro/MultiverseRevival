"""ytmap.py <frames.npy> <track.npz> <first> <last+1> <out>: one area as a map (median of up to 45 looks at every 16 px block) + <out>.png"""
import sys,numpy as np
from PIL import Image
F=np.load(sys.argv[1],mmap_mode='r');z=np.load(sys.argv[2]);a,b,o=int(sys.argv[3]),int(sys.argv[4]),sys.argv[5];P=z['p'][a-z['a']:b-z['a']];P=P-P.min(0);W,H=P.max(0)+[416,240];B=16
fr=np.asarray(F[a:b]);n=len(fr);ok=np.ones((240,416),bool);ok[8:44,8:72]=0;ok[8:58,286:412]=0;ok[8:46,186:234]=0;ok[:2]=0;ok[-2:]=0;ok[:,:2]=0;ok[:,-2:]=0
M=np.zeros((H,W,4),np.uint8);BU=np.zeros((H,W,3),np.uint8)
for y in range(0,H,B):
    for x in range(0,W,B):
        h,w=min(B,H-y),min(B,W-x);X=x-P[:,0];Y=y-P[:,1];K=np.nonzero((X>-w)&(X<416)&(Y>-h)&(Y<240))[0]
        if not len(K):continue
        if len(K)>70:K=K[np.linspace(0,len(K)-1,70).astype(int)]
        S=np.full((len(K),h,w,3),np.nan,np.float32)
        for q,k in enumerate(K):
            u,v=X[k],Y[k];y0,y1,x0,x1=max(0,v),min(240,v+h),max(0,u),min(416,u+w);m=ok[y0:y1,x0:x1];S[q,y0-v:y1-v,x0-u:x1-u]=np.where(m[...,None],fr[k,y0:y1,x0:x1],np.nan)
        c=(~np.isnan(S[...,0])).sum(0)
        if c.max()==0:continue
        with np.errstate(all='ignore'):
            import warnings;warnings.simplefilter('ignore');M[y:y+h,x:x+w,:3]=np.nan_to_num(np.nanmedian(S,0));M[y:y+h,x:x+w,3]=np.minimum(c,255)
np.savez_compressed(o+'.npz',m=M,p=P,a=a);Image.fromarray(M[...,:3]).save(o+'.png');print(o,W,H,'unseen %.1f%%'%(100*(M[...,3]==0).mean()),flush=True)
