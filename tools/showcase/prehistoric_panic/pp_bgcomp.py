import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
from pp_bgfit import *
from PIL import Image
import warnings;warnings.simplefilter('ignore')
def comp(rx,ry,keep=None,per=None,step=1,ox0=0):
    ws=per or int(P[:,0].max()*rx)+430;hs=int(P[:,1].max()*ry)+244;st=[[] for _ in range(ws//32+1)]
    out=np.zeros((hs,ws,3),np.float32);cnt=np.zeros((hs,ws),int);sprd=np.zeros((hs,ws))
    for bx in range(0,ws,32):
        L_=[]
        for a,m,x,y in S[::step]:
            ox,oy=int(round(x*rx))+ox0,int(round(y*ry));mm=m if keep is None else m&keep(a)
            buf=np.full((hs,32,3),np.nan,np.float32);any_=0
            for k in ([0] if not per else range(-3,4)):
                c0=bx-ox+(k*per if per else 0);l,r=max(0,c0),min(426,c0+32)
                if r<=l:continue
                y0=max(0,oy);t=buf[oy:oy+240,l-c0:r-c0];src=np.where(mm[:,l:r,None],a[:,l:r],np.nan);t[...]=np.where(np.isnan(t),src,t);any_=1
            if any_ and not np.isnan(buf).all():L_.append(buf)
        if L_:
            A=np.stack(L_);w=min(32,ws-bx);out[:,bx:bx+w]=np.nan_to_num(np.nanmedian(A,0))[:,:w];cnt[:,bx:bx+w]=(~np.isnan(A[...,0])).sum(0)[:,:w];sprd[:,bx:bx+w]=np.nan_to_num(np.nanmedian(np.abs(A-np.nanmedian(A,0)),0).sum(2))[:,:w]
    return out,cnt,sprd
if __name__=='__main__':
    o,c,s=comp(.5,1.);np.savez('C:/mvr_video/work/pp/bg_a.npz',o=o,c=c,s=s);Image.fromarray(o[:400].astype(np.uint8)).resize((o.shape[1]*2,800),0).save('C:/mvr_video/work/m.png');print(o.shape)
