import numpy as np,sys
from PIL import Image
F=np.load('C:/mvr_video/work/cc/f.npy',mmap_mode='r')
def comp(I,X,Y=None,cap=lambda i:False,H=240):
    """median map; weights sharp (slow) frames first"""
    X=np.asarray(X);W=X.max()+426;sp=np.abs(np.gradient(X.astype(float)));out=np.zeros((240,W,3),np.uint8);cnt=np.zeros((240,W),np.uint8)
    hud=np.ones((240,426),bool);hud[:,:7]=0;hud[:,418:]=0;hud[8:40,14:68]=0;hud[10:42,196:230]=0;hud[8:40,294:414]=0
    for bx in range(0,W,24):
        L=[]
        J=[k for k in range(len(I)) if X[k]<bx+24 and X[k]+426>bx]
        J.sort(key=lambda k:(sp[k]>1.5,sp[k]));J=J[:60]
        for k in J:
            m=hud.copy()
            if cap(I[k]):m[192:226,55:365]=0
            c0=bx-X[k];l,r=max(0,c0),min(426,c0+24);b=np.full((240,24,3),np.nan,np.float32);b[:,l-c0:r-c0]=np.where(m[:,l:r,None],np.asarray(F[I[k]])[:,l:r],np.nan);L.append(b)
        if L:
            A=np.stack(L);w=min(24,W-bx);out[:,bx:bx+w]=np.nan_to_num(np.nanmedian(A,0))[:,:w];cnt[:,bx:bx+w]=(~np.isnan(A[...,0])).sum(0)[:,:w]
    return out,cnt
if __name__=='__main__':
    import warnings;warnings.simplefilter('ignore')
    n=sys.argv[1];z=np.load(f'C:/mvr_video/work/cc/{n}snap.npz');w,c=comp(z['i'],z['x'][:,0],cap=lambda i:i<76);np.savez(f'C:/mvr_video/work/cc/{n}.npz',w=w,c=c);print(n,w.shape)
