import sys,numpy as np;sys.path.insert(0,'mm')
from PIL import Image
from scipy import ndimage as nd
from sheet import get
from rock import rock
H,W=240,512
L=[[] for _ in range(1)];acc=np.full((90,H,W,3),np.nan,np.float32);cnt=np.zeros((H,W),int)
for n in 'ABC':
    a,R,S,v,k,h,w=rock(n);sk=nd.binary_erosion(nd.binary_opening(v<-.12,np.ones((3,3))),iterations=2);z=np.load(f'mm/m{n}.npz')
    for i,p in list(zip(z['i'],z['p']))[::7]:
        f=get(int(i)).astype(np.float32);x=int(round(p[0]));m=np.zeros((240,416),bool);q=sk[:240,x:x+416];m[:q.shape[0],:q.shape[1]]=q;m[8:40,6:66]=False;m[8:46,186:234]=False;m[8:60,286:414]=False
        s=nd.uniform_filter(f.sum(2),21);m&=(f.sum(2)<92)&(f[...,2]>f[...,0]+2)&(f[...,2]>f[...,1]+3);c=int(round(p[0]*.5));X=(c+np.arange(416))%W;Y,Q=np.nonzero(m);XX=X[Q];n0=cnt[Y,XX];g=n0<90;acc[n0[g],Y[g],XX[g]]=f[Y[g],Q[g]];cnt[Y[g],XX[g]]+=1
med=np.nanmedian(acc,0);z=np.load('mm/bg.npz');o,d=z['o'],z['d'];both=(d>=50)&(cnt>5);r=[np.median(med[both][:,c]/np.maximum(o[both][:,c],1)) for c in range(3)];print('dark factor',r,'seen',(cnt>2).mean(),((cnt>2)|(d>=50)).mean())
q=med/np.array(r);np.savez_compressed('mm/bg2.npz',q=q,c=cnt)
u=np.where((d>=50)[...,None],o,np.where((cnt>2)[...,None],q,[255,0,0]));u=np.nan_to_num(u);Image.fromarray(np.clip(np.concatenate([u,np.where((cnt>2)[...,None],np.nan_to_num(q),0)])*2,0,255).astype(np.uint8)).resize((1536,1440),0).save('mm/bg.png')
