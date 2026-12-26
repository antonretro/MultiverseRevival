import numpy as np
from PIL import Image
F=np.load('C:/mvr_video/work/pp/f.npy',mmap_mode='r');P=np.load('C:/mvr_video/work/pp/pos.npy');n=min(len(F),len(P))
d=np.abs(np.diff(P,axis=0)).max(1);sp=np.maximum(np.r_[9,d],np.r_[d,9])[:n]
old=np.asarray(Image.open('C:/mvr_video/work/prehist_world.png').convert('RGB'));H,WW=max(old.shape[0],P[:,1].max()+240),max(old.shape[1],P[:,0].max()+426)
def hud(i):
    m=np.ones((240,426),bool);m[:24,12:64]=0;m[8:58,188:232]=0;m[:24,296:]=0;m[24:52,340:]=0;m[:,:7]=0;m[:,414:]=0
    if i<75 or 165<i<205:m[196:224,40:390]=0
    return m
def run():
    out=np.zeros((H,WW,3),np.uint8);kind=np.zeros((H,WW),np.uint8);R=range(14,n)
    U=[(1,[i for i in R if sp[i]<=1]),(2,[i for i in R if 1<sp[i]<=6]),(3,list(R))]
    for lim,S in U:
        for y0 in range(0,H,32):
            for x0 in range(0,WW,32):
                need=kind[y0:y0+32,x0:x0+32]==0
                if not need.any():continue
                V=[i for i in S if P[i,0]<x0+32 and P[i,0]+426>x0 and P[i,1]<y0+32 and P[i,1]+240>y0]
                if not V:continue
                V=V[::max(1,len(V)//40)];h,w=need.shape;st=np.full((len(V),h,w,3),np.nan,np.float32)
                for k,i in enumerate(V):
                    a,b=max(x0,P[i,0]),min(x0+w,P[i,0]+426);c,e=max(y0,P[i,1]),min(y0+h,P[i,1]+240)
                    f=np.asarray(F[i][c-P[i,1]:e-P[i,1],a-P[i,0]:b-P[i,0]]).astype(np.float32);f[~hud(i)[c-P[i,1]:e-P[i,1],a-P[i,0]:b-P[i,0]]]=np.nan;st[k,c-y0:e-y0,a-x0:b-x0]=f
                cnt=(~np.isnan(st[...,0])).sum(0);g=need&(cnt>=(3 if lim<3 else 1))
                if g.any():out[y0:y0+h,x0:x0+w][g]=np.nanmedian(st[:,g],0).astype(np.uint8);kind[y0:y0+h,x0:x0+w][g]=lim
    return out,kind
if __name__=='__main__':
    import warnings;warnings.simplefilter('ignore')
    o,k=run();Image.fromarray(o).save('C:/mvr_video/work/pp/world.png');np.save('C:/mvr_video/work/pp/kind.npy',k);print(o.shape,[(k==i).mean().round(3) for i in range(4)],P[0])
    Image.fromarray(o[:400]).save('C:/mvr_video/work/m.png')
