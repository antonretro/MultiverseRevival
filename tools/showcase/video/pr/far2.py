"""far2.py <frames> <track> <first> <last> <map> <out>: as far.py at half speed, but only what does not move along with the level, or has one of the far layer's plain colours"""
import sys,numpy as np
from PIL import Image
f,t,a,b,mp,o=sys.argv[1:7];a,b=int(a),int(b);L=512
F=np.load(f,mmap_mode='r');z=np.load(t);P=z['p'];A0=int(z['a']);M=np.load(mp)['m'][...,:3].astype(np.float32)
PAL=np.array([(255,205,202),(3,151,18),(26,92,0),(0,108,48),(200,229,240),(54,102,0),(64,104,0)],np.float32)
y0=0;H=M.shape[0];n=50;S=np.full((n,H,L,3),-999,np.float32);c=np.zeros((H,L),np.int32)
hud=np.ones((240,416),bool);hud[6:44,6:74]=0;hud[6:60,284:414]=0;hud[6:48,184:236]=0;hud[-3:]=0;hud[:3]=0
rng=np.random.default_rng(1)
for i in rng.permutation(np.unique(np.linspace(a,b-1,260).astype(int))):
    g=np.asarray(F[i]).astype(np.float32);px,py=P[i-A0];Q=np.full((240,416,3),-999,np.float32);yy=slice(max(0,py),min(H,py+240));xx=slice(max(0,px),min(M.shape[1],px+416));Q[yy.start-py:yy.stop-py,xx.start-px:xx.stop-px]=M[yy,xx]
    pal=(np.abs(g[:,:,None]-PAL).sum(3).min(2)<20);lev=np.abs(g-Q).sum(2)<45
    k=hud&(pal|~lev);ys,xs=np.nonzero(k);X=(xs+px//2)%L;Y=ys+py;q=(Y>=0)&(Y<H);ys,xs,X,Y=ys[q],xs[q],X[q],Y[q];j=c[Y,X];q=j<n;S[j[q],Y[q],X[q]]=g[ys[q],xs[q]];c[Y[q],X[q]]+=1
O=np.zeros((H,L,3),np.float32);N=np.zeros((H,L),np.int32)
for y in range(H):
    s=S[:,y];m=s[...,0]>-1;d=np.abs(s[:,None]-s[None]).sum(3)<26;d&=m[:,None]&m[None];v=d.sum(1);w=v.argmax(0);x=np.arange(L);best=d[w,:,x].T
    O[y]=np.stack([(np.where(best,s[...,ch],0).sum(0)/np.maximum(best.sum(0),1)) for ch in range(3)],-1);N[y]=np.where(m.sum(0)>0,np.where(v.max(0)*2.2>m.sum(0),v.max(0),1),0)
np.savez_compressed(o+'.npz',m=O,n=N);Image.fromarray(np.where((N>2)[...,None],O,[255,0,255]).astype(np.uint8)).save(o+'.png');print(o,(N>2).mean())
