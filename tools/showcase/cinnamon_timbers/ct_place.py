"""find every place of each finished piece in the sharp map (all flips), judged on its detailed pixels only"""
import numpy as np,pickle,concurrent.futures as cf
from scipy.signal import fftconvolve
from PIL import Image
W=np.asarray(Image.open('sharp_world.png')).astype(np.float32);PAD=70
A=dict(pickle.load(open('kit_final.pkl','rb'))['art']);A['canopy']=np.load('canopy.npz')['p']
def run(n):
    p=A[n].astype(np.float32);flat=np.array([190,98,53]);res=[]
    IP=np.pad(W,((PAD,PAD),(PAD,PAD),(0,0)));V=np.pad((W.sum(2)>3).astype(np.float32),PAD);I2=(IP**2).sum(2)
    for fx in(0,1):
        for fy in(0,1):
            q=p[:,::-1] if fx else p;q=q[::-1] if fy else q;m=(q[...,3]>0);det=m&(np.abs(q[...,:3]-flat).sum(2)>36);w=det.astype(np.float32);T=q[...,:3]*w[...,None]
            f=lambda a,b:fftconvolve(a,b[::-1,::-1],'valid')
            nn=f(V,w);e=(f(I2,w)-2*sum(f(IP[...,c],T[...,c]) for c in range(3))+f(V,(T**2).sum(2)))/np.maximum(nn,1);e[nn<w.sum()*.22]=1e12
            for _ in range(16):
                y,x=np.unravel_index(e.argmin(),e.shape);s=float(e[y,x])
                if s>1e4*1.1:break
                a=IP[y:y+q.shape[0],x:x+q.shape[1]];v=V[y:y+q.shape[0],x:x+q.shape[1]]>0;blur=104*16-PAD<x-0<140*16
                g=np.abs(a-q[...,:3]).sum(2)<(95 if blur else 70);k=(det&v);res.append((round(float(g[k].mean()),2),int((g&k).sum()),n,x-PAD,y-PAD,fx,fy));e[max(0,y-5):y+6,max(0,x-5):x+6]=1e12
    return res
if __name__=='__main__':
    with cf.ThreadPoolExecutor(3) as ex:R=sum(ex.map(run,['canopy','cluster','bush','swirl','curl','flower','plant','sign','fence']),[])
    R.sort(key=lambda r:(r[2],-r[0]));pickle.dump(R,open('places.pkl','wb'));last=None
    for r in R:
        if r[0]>=.3:print(('\n'+r[2]+': ' if r[2]!=last else '')+f"{r[0]}/{r[1]}@{r[3]},{r[4]}{'H' if r[5] else ''}{'V' if r[6] else ''}",end='  ');last=r[2]
