import sys, numpy as np
from PIL import Image
def compose(F, P, mode='median'):
    xs=P[:,0].astype(int); ys=P[:,1].astype(int)
    mnx,mny=xs.min(),ys.min(); H,W=F.shape[1:3]
    WW=xs.max()-mnx+W; HH=ys.max()-mny+H
    out=np.zeros((HH,WW,3),np.uint8); cnt=np.zeros((HH,WW),np.int32)
    # dedupe consecutive identical positions (keep first, middle, last)
    keep=[]; 
    for i in range(len(F)):
        if i==0 or (xs[i],ys[i])!=(xs[i-1],ys[i-1]) or i%8==0: keep.append(i)
    for c0 in range(0,WW,128):
        c1=min(WW,c0+128); stack=[]
        for i in keep:
            x0=xs[i]-mnx; y0=ys[i]-mny
            if x0>=c1 or x0+W<=c0: continue
            buf=np.full((HH,c1-c0,3),255,np.uint8); m=np.zeros((HH,c1-c0),bool)
            a,b=max(c0,x0),min(c1,x0+W)
            buf[y0:y0+H,a-c0:b-c0]=F[i][:,a-x0:b-x0]; m[y0:y0+H,a-c0:b-c0]=True
            stack.append((buf,m))
        if not stack: continue
        B=np.stack([s[0] for s in stack]).astype(np.float32); M=np.stack([s[1] for s in stack])
        B[~M]=np.nan
        med=np.nanmedian(B,axis=0)
        cnt[:,c0:c1]=M.sum(0)
        out[:,c0:c1]=np.nan_to_num(med,nan=0).astype(np.uint8)
    return out,cnt,(mnx,mny)
if __name__=='__main__':
    F=np.load(sys.argv[1]); P=np.load(sys.argv[2]); n=int(sys.argv[4]) if len(sys.argv)>4 else len(F)
    out,cnt,o=compose(F[:n],P[:n]); Image.fromarray(out).save(sys.argv[3]); np.save(sys.argv[3]+'.cnt.npy',cnt); print(out.shape,o)
