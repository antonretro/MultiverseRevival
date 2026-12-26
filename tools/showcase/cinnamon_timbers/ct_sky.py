import numpy as np
from ct_art import owners,L
O=owners();F=np.load('ct10.npy',mmap_mode='r');P=np.load('ct10_pos.npy').round().astype(int)
free=np.ones((L.H*16,L.W*16),bool)
for (x,y) in O:
    free[y*16:y*16+16,x*16:x*16+16]=0
for a,b,c,d in L.decor:free[int(c*16):int(np.ceil(d*16)),int(a*16):int(np.ceil(b*16))]=0
free2=[]
for cx,cy,w,h,t in L.broke:
    m=np.ones((h*16+16,w*16),bool)
    for x in range(cx,cx+w):
        for y in range(cy-1,cy+h):
            if any(kx<=x<kx+kw and ky<=y<L.H for _,kx,kw,ky,bd in L.semi) or (x,y) in L.g or any(sx<=x<sx+sw and sy<=y<sy+sh for sx,sy,sw,sh in L.solid):m[(y-cy+1)*16:(y-cy+2)*16,(x-cx)*16:(x-cx+1)*16]=0
    free2.append((cx*16,cy*16-16,m,t))
sp=np.r_[0,np.abs(np.diff(P[:,0]))]
use=[i for i in range(10,425) if sp[i]<=12 and sp[min(i+1,len(sp)-1)]<=12]
print(len(use),'frames');rows=dict(top=(18,42),sun=(48,108),hill=(108,134),mid=(134,152),low=(152,175))
cols=np.arange(4,420,1)
def data(y0,y1):
    fr=np.stack([F[i][y0:y1:2,4:420] for i in use]).astype(np.int16);m=np.zeros(fr.shape[:3],bool)
    for k,i in enumerate(use):
        yy=np.arange(y0,y1,2)+P[i,1]-0;yy=np.clip(yy-0,0,239);m[k]=free[np.clip(yy,0,239)][:,np.clip(cols+P[i,0],0,L.W*16-1)]
    return fr,m
if __name__=='__main__':
    for n,(y0,y1) in rows.items():
        fr,m=data(y0,y1);sc=[]
        for r in np.arange(0,1.01,.02):
            off=np.round(P[use,0]*r).astype(int);w=420+off.max()+8;s=np.zeros((fr.shape[1],w,3));q=np.zeros((fr.shape[1],w));c=np.zeros((fr.shape[1],w))
            for k in range(len(use)):
                a,b=off[k],off[k]+416;v=fr[k]*m[k][...,None];s[:,a:b]+=v;q[:,a:b]+=(v.astype(np.int64)**2).sum(2);c[:,a:b]+=m[k]
            ok=c>3;var=(q[ok]/c[ok]-((s[ok]/c[ok][:,None])**2).sum(1));sc.append((round(float((var*c[ok]).sum()/c[ok].sum()),1),round(r,2)))
        sc.sort();print(n,sc[:4],'worst',sc[-1])
