import numpy as np
from PIL import Image
c=np.load('sp/cam.npy').copy();c[1169:1572,0]-=5;c[3433:3610,0]-=5;c[:,1]=np.where(np.arange(len(c))<2298,c[:,1],c[:,1]);np.save('sp/cam2.npy',c)
B=np.concatenate([np.load(f'sp/v{k}.npz')['b'] for k in range(3)])
for n,a,b in(('1',50,2295),('2',2328,4710),('2b',4738,4863),('3',4884,6170)):
    p=c;q=p[a:b];o=np.array([p[a:b,0].min()//16*16,(p[a:b,1].min()+8)//16*16-16]);w,h=(q.max(0)-o)+(416,240);w+=16;h+=16;s=np.zeros((h,w),np.float32);k=s.copy();m=np.ones((240,416),bool);m[0:42,0:84]=0;m[0:42,270:416]=0;m[0:4]=0;m[236:]=0
    for i in range(a,b,2):
        f=np.unpackbits(B[i]).reshape(240,416)
        if f.mean()<.03:continue
        x,y=p[i]-o;s[y:y+240,x:x+416]+=f*m;k[y:y+240,x:x+416]+=m
    np.savez_compressed(f'sp/m{n}.npz',r=s/np.maximum(k,1),c=k,o=o);print(n,w,h,o)
