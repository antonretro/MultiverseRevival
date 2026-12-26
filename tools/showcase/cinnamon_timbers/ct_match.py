import numpy as np,ct_layout as L
from scipy.signal import fftconvolve
from ct_decor import cut,BARK,W
X0,X1=100*16,146*16;I=W[:,X0:X1].astype(np.float32)
def blur(p,k):
    a=(p[...,3]>0).astype(np.float32);q=p[...,:3].astype(np.float32)*a[...,None];pad=np.pad(q,((0,0),(k,k),(0,0)));pa=np.pad(a,((0,0),(k,k)));o=np.zeros_like(pad);oa=np.zeros_like(pa)
    for s in range(-k,k+1):o+=np.roll(pad,s,1);oa+=np.roll(pa,s,1)
    m=oa>=(2*k+1)*.99;return np.where(m[...,None],o/np.maximum(oa,1)[...,None],0),m.astype(np.float32)
Pad=64;IP=np.pad(I,((Pad,Pad),(0,0),(0,0)),constant_values=0);V=np.pad(np.ones(I.shape[:2],np.float32),((Pad,Pad),(0,0)));I2=(IP**2).sum(2)
def find(p,tag,out,k=3,step=1):
    for fx in (0,1):
        for fy in (0,1):
            q=p[:,::-1] if fx else p;q=q[::-1] if fy else q;T,m=blur(q,k);n=fftconvolve(V,m[::-1,::-1],'valid')
            c=sum(fftconvolve(IP[...,ch],T[::-1,::-1,ch],'valid') for ch in range(3));i2=fftconvolve(I2,m[::-1,::-1],'valid');t2=fftconvolve(V,(T**2).sum(2)[::-1,::-1],'valid')
            e=(i2-2*c+t2)/np.maximum(n,1);e[n<m.sum()*.6]=1e9
            for _ in range(2):
                y,x=np.unravel_index(e.argmin(),e.shape);out.append((float(e[y,x])**.5,tag,fx,fy,(x+k+X0)/16,(y-Pad)/16));e[max(0,y-8):y+8,max(0,x-20):x+20]=1e9
if __name__=='__main__':
    out=[]
    for k in (2,5,6,9,13,14,16,17,18,19,21,33,34,35,41,42,46,53,58):
        x0,y0,p=cut(L.decor[k],bark=True);ys,xs=np.where(p[...,3]>0);p=p[ys.min():ys.max()+1,xs.min():xs.max()+1];find(p,(k,p.shape[1],p.shape[0]),out)
    out.sort(key=lambda t:t[0])
    for e,t,fx,fy,x,y in out[:34]:print(round(e,1),t,'H' if fx else '-','V' if fy else '-',round(x,2),round(y,2))
