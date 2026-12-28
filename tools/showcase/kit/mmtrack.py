"""mmtrack.py <frames.npy> <first> <last> <out.npz>: camera path of a dark room (light and dark are part of the level, so plain matching works); mosaic = mean of all frames"""
import sys,numpy as np
from PIL import Image
f,a,b,o=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]),sys.argv[4];F=np.load(f,mmap_mode='r');b=min(b,len(F));V=len(sys.argv)>5
def prep(i):q=np.asarray(F[i]).astype(np.float32).sum(2);return np.log(q+12)
def cost(p,q,dx,dy):
    h,w=p.shape;x0,x1=max(0,dx),min(w,w+dx);y0,y1=max(0,dy),min(h,h+dy);d=np.abs(p[y0:y1:2,x0:x1:2]-q[y0-dy:y1-dy:2,x0-dx:x1-dx:2]);return np.minimum(d,.6).mean()
cy=slice(34,232);BX,BY=(60,3000) if V else (3000,60);S=np.zeros((240+2*BY,416+2*BX),np.float32);N=np.zeros_like(S)     # the growing map (log brightness)
def put(q,x,y):S[BY+y+34:BY+y+232,BX+x+2:BX+x+416]+=q[34:232,2:];N[BY+y+34:BY+y+232,BX+x+2:BX+x+416]+=1
def fit(q,x,y):
    if x+BX<0 or y+BY<0:return 9
    n=N[BY+y+34:BY+y+232:2,BX+x+2:BX+x+416:2];s=S[BY+y+34:BY+y+232:2,BX+x+2:BX+x+416:2];m=n>0
    return np.minimum(np.abs(s[m]/n[m]-q[34:232:2,2:416:2][m]),.6).mean()+.004*(~m).mean() if m.mean()>.3 else 9
P=[(0,0)];v=0;k=prep(a);put(k,0,0)
for i in range(a+1,b):
    q=prep(i);A,B=k[cy],q[cy];x,y=P[-1];C=sorted((cost(A,B,d,0) if not V else cost(A,B,0,d),d) for d in range(-28,29))[:3]
    T={d+e for _,d in C for e in(-1,0,1)}|{v+e for e in range(-3,4)};c,d=min((fit(q,x+(0 if V else d),y+(d if V else 0))+.0004*abs(d-v),d) for d in T);v=d
    P.append((x+(0 if V else d),y+(d if V else 0)));put(q,*P[-1]);k=q
P=np.array(P);P=P-P.min(0);W,H=416+P[:,0].max(),240+P[:,1].max();s=np.zeros((H,W,3),np.float64);n=np.zeros((H,W,1))
m=np.ones((240,416,1));m[:34,:80]=0;m[:20,290:]=0;m[:2]=0;m[:,:2]=0
for i,(x,y) in zip(range(a,b),P):s[y:y+240,x:x+416]+=np.asarray(F[i])*m;n[y:y+240,x:x+416]+=m
M=(s/np.maximum(n,1)).astype(np.float32);np.savez_compressed(o,M=M,P=P,n=n[...,0]);Image.fromarray((255*(M/255)**.55).clip(0,255).astype(np.uint8)).save(o[:-3]+'png');print(o,M.shape,P[::max(1,len(P)//12)].tolist())
