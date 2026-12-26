import numpy as np,pickle,sys,concurrent.futures as cf
from scipy.signal import fftconvolve
from ct_decor import cut,L,W
from ct_match import blur
K=dict(C=9,E=14,B=13,S=1,K=18,D=16,F=42,A=4,G=19)
FL=np.array([190,98,53])
def tpl(k):
    x0,y0,p=cut(L.decor[K[k]],bark=True);ys,xs=np.where(p[...,3]>0);y,x=ys.min(),xs.min();return x0+x,y0+y,p[y:ys.max()+1,x:xs.max()+1]
def run(k):
    X,Y,p=tpl(k);res=[];Pad=48;IP=np.pad(W.astype(np.float32),((Pad,Pad),(0,0),(0,0)));V=np.pad((W.sum(2)>3).astype(np.float32),((Pad,Pad),(0,0)))
    if k!='C':V[:,:0]=0
    for zone,kk in (((0,104*16),0),((102*16,142*16),3),((138*16,172*16),0)):
        I=IP[:,zone[0]:zone[1]];v=V[:,zone[0]:zone[1]];I2=(I**2).sum(2)*v;Iv=I*v[...,None]
        for fx in (0,1):
            for fy in (0,1):
                q=p[:,::-1] if fx else p;q=q[::-1] if fy else q;T,m=blur(q,kk)
                # robust: count matching pixels by blocks -> use mean abs via 2 passes of ssd on halves
                n=fftconvolve(v,m[::-1,::-1],'valid');c=sum(fftconvolve(Iv[...,ch],T[::-1,::-1,ch],'valid') for ch in range(3));i2=fftconvolve(I2,m[::-1,::-1],'valid');t2=fftconvolve(v,(T**2).sum(2)[::-1,::-1],'valid')
                e=np.sqrt(np.maximum(0,(i2-2*c+t2)/np.maximum(n,1)));e[n<m.sum()*.35]=1e9
                for _ in range(14):
                    y,x=np.unravel_index(e.argmin(),e.shape);s=float(e[y,x])
                    if s>62:break
                    # exact share of good pixels at this place
                    a=I[y:y+T.shape[0],x:x+T.shape[1]];mm=(m>0)&(v[y:y+T.shape[0],x:x+T.shape[1]]>0)&(np.abs(T-FL).sum(2)>36);tot=((m>0)&(np.abs(T-FL).sum(2)>36)).sum();good=0 if mm.sum()<.3*tot else float((np.abs(a-T).sum(2)<(60 if kk==0 else 45))[mm].mean())
                    res.append((round(good,2),round(s,1),k,fx,fy,(x+kk+zone[0]),y-Pad));e[max(0,y-7):y+8,max(0,x-7):x+8]=1e9
    return res
if __name__=='__main__':
    with cf.ThreadPoolExecutor(3) as ex:R=sum(ex.map(run,K),[])
    R=[r for r in R if r[0]>=.6];R.sort(key=lambda r:(r[2],-r[0]));pickle.dump(R,open('kit.pkl','wb'))
    for k in K:
        X,Y,p=tpl(k);print(k,p.shape[1],p.shape[0],'src',round(X/16,2),round(Y/16,2),' '.join(f"{r[0]:.2f}@{r[5]/16:.2f},{r[6]/16:.2f}{'H' if r[3] else ''}{'V' if r[4] else ''}" for r in R if r[2]==k))
