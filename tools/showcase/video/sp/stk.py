import numpy as np
from PIL import Image
d=np.load('sp/step.npy');p=np.cumsum(d[:,:2],0).astype(int);P=[np.load(f'sp/v{k}.npz')['b'] for k in range(3)];C=np.concatenate([np.load(f'sp/v{k}.npz')['c'] for k in range(3)]);B=np.concatenate(P)
for n,a,b in(('1',50,2295),('2',2328,4710),('2b',4738,4863),('3',4884,6287)):
    q=p[a:b];o=q.min(0);w,h=(q.max(0)-o)+(416,240);s=np.zeros((h,w),np.float32);c=np.zeros((h,w),np.float32);m=np.ones((240,416),bool);m[0:27,0:72]=0;m[0:30,286:416]=0
    for i in range(a,b,3):
        x,y=p[i]-o;f=np.unpackbits(B[i]).reshape(240,416);s[y:y+240,x:x+416]+=f*m;c[y:y+240,x:x+416]+=m
    r=s/np.maximum(c,1);np.savez_compressed(f'sp/m{n}.npz',r=r,c=c,o=o);print(n,w,h,'colour',np.median(C[a:b],0),'grid offset?',[int(np.abs(np.diff(r>.5,axis=1)).sum(0)[k::16].sum()) for k in range(16)],[int(np.abs(np.diff(r>.5,axis=0)).sum(1)[k::16].sum()) for k in range(16)])
    g=np.dstack([r*200,r*200,r*200]);g[c==0]=(60,0,0);Image.fromarray(g.astype(np.uint8)).save(f'sp/m{n}.png')
