"""far.py <frames> <track> <first> <last> <ratio> <out> [width] : the layer behind everything (most common colour at each of its places), ground colours left out"""
import sys,numpy as np
from PIL import Image
DR=float(sys.argv[8]) if len(sys.argv)>8 else 0.
f,t,a,b,r,o=sys.argv[1:7];a,b,r=int(a),int(b),float(r);L=int(sys.argv[7]) if len(sys.argv)>7 else 512
F=np.load(f,mmap_mode='r');z=np.load(t);P=z['p'];A0=int(z['a'])
G=np.array([(114,78,42),(150,110,78),(170,130,100),(192,150,120),(0,165,0),(0,204,0),(0,192,0),(0,132,0),(72,42,18),(0,0,0),(255,255,255),(210,170,140),(148,108,82),(56,30,10)],np.float32)
y0=P[a-A0:b-A0,1].min();H=240+int(np.ptp(P[a-A0:b-A0,1]));n=60;idx=np.unique(np.linspace(a,b-1,180).astype(int))
S=np.full((n,H,L,3),-999,np.float32);c=np.zeros((H,L),np.int32)
hud=np.ones((240,416),bool);hud[6:44,6:74]=0;hud[6:60,284:414]=0;hud[6:48,184:236]=0;hud[-3:]=0;hud[:3]=0
rng=np.random.default_rng(1)
for i in rng.permutation(idx):
    g=np.asarray(F[i]).astype(np.float32);k=hud&(np.abs(g[:,:,None]-G).sum(3).min(2)>14);px,py=P[i-A0];ys,xs=np.nonzero(k);X=(xs+int(round(px*r+DR*(i-a))))%L;Y=ys+py-y0;j=c[Y,X];q=j<n;S[j[q],Y[q],X[q]]=g[ys[q],xs[q]];c[Y[q],X[q]]+=1
O=np.zeros((H,L,3),np.float32);V=np.zeros((H,L),np.float32)
for y in range(H):
    s=S[:,y];m=s[...,0]>-1;d=np.abs(s[:,None]-s[None]).sum(3)<26;d&=m[:,None]&m[None];v=d.sum(1);w=v.argmax(0);x=np.arange(L);best=d[w,:,x].T                      # samples x samples x L
    O[y]=np.stack([(np.where(best,s[...,ch],0).sum(0)/np.maximum(best.sum(0),1)) for ch in range(3)],-1);V[y]=v.max(0)/np.maximum(m.sum(0),1)*(v.max(0)>1)
np.savez_compressed(o+'.npz',m=O,v=V,n=c,y0=y0,r=r);Image.fromarray(np.where((c>1)[...,None],O,[255,0,255]).astype(np.uint8)).save(o+'.png');print(o,O.shape,round(float(V.mean()),2))
