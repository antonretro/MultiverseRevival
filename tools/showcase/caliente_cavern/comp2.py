"""map of the dark cave: every frame's light is divided out against a common local brightness, then the median"""
import numpy as np,warnings
from PIL import Image
from scipy.ndimage import uniform_filter
warnings.simplefilter('ignore')
F=np.load('C:/mvr_video/work/cc/f.npy',mmap_mode='r')
z=np.load('C:/mvr_video/work/cc/Dpos.npz');I,X=z['i'],z['x']
W,H=X.max(0)+[426,240];sp=np.abs(np.diff(X,axis=0,prepend=X[:1])).sum(1)
def frame(k):
    a=np.asarray(F[I[k]]).astype(np.float32);l=a.sum(2)+24;L=uniform_filter(l,21)
    M=np.ones((240,426),bool);M[:,:8]=0;M[:,417:]=0;M[8:42,12:70]=0;M[10:42,194:232]=0;M[8:42,292:414]=0
    if I[k]>=675:M[168:226,75:350]=0
    a=np.where(M[...,None],a,np.nan);return a,np.where(M,L,np.nan)
def block(bx,by,B=32):
    J=[k for k in range(len(I)) if X[k,0]<bx+B and X[k,0]+426>bx and X[k,1]<by+B and X[k,1]+240>by]
    if not J:return bx,by,None
    J.sort(key=lambda k:sp[k]);J=J[:70];A=[];G=[]
    for k in J:
        a,L=fr[k];b=np.full((B,B,3),np.nan,np.float32);g=np.full((B,B),np.nan,np.float32);x,y=bx-X[k,0],by-X[k,1]
        x0,x1,y0,y1=max(0,x),min(426,x+B),max(0,y),min(240,y+B);b[y0-y:y1-y,x0-x:x1-x]=a[y0:y1,x0:x1];g[y0-y:y1-y,x0-x:x1-x]=L[y0:y1,x0:x1];A.append(b);G.append(g)
    A,G=np.stack(A),np.stack(G);t=np.nanpercentile(G,80,0);n=A*(t/G)[...,None]
    w=G>=np.nanpercentile(G,35,0);n=np.where(w[...,None],n,np.nan);return bx,by,(np.nanmedian(n,0),(~np.isnan(G)).sum(0))
import sys,subprocess
if len(sys.argv)>1:                                                    # one strip of the map
    q=int(sys.argv[1]);bs=[x for x in range(0,W,32)][q*((W+31)//32)//4:(q+1)*((W+31)//32)//4];fr={k:frame(k) for k in range(len(I)) if X[k,0]<bs[-1]+32 and X[k,0]+426>bs[0]}
    r=[block(x,y) for y in range(0,H,32) for x in bs];r=[t for t in r if t[2]];np.savez(f'C:/mvr_video/work/cc/strip{q}.npz',p=np.array([t[:2] for t in r]),a=np.stack([t[2][0] for t in r]),c=np.stack([t[2][1] for t in r]));sys.exit()
pr=[subprocess.Popen([sys.executable,__file__,str(q)],stdout=subprocess.DEVNULL) for q in range(4)];assert all(p.wait()==0 for p in pr)
out=np.zeros((H,W,3),np.uint8);cnt=np.zeros((H,W),np.uint8)
for q in range(4):
    z=np.load(f'C:/mvr_video/work/cc/strip{q}.npz')
    for (bx,by),m,c in zip(z['p'],z['a'],z['c']):h,w=min(32,H-by),min(32,W-bx);out[by:by+h,bx:bx+w]=np.clip(np.nan_to_num(m),0,255)[:h,:w];cnt[by:by+h,bx:bx+w]=np.minimum(c,255)[:h,:w]
np.savez('C:/mvr_video/work/cc/D.npz',w=out,c=cnt)
v=(255*(out/255.)**.75).astype(np.uint8);n=(W+819)//820;im=Image.new('RGB',(1640,n*(H*2+8)))
for k in range(n):q=v[:,k*820:k*820+820];im.paste(Image.fromarray(q).resize((q.shape[1]*2,H*2),0),(0,k*(H*2+8)))
im.save('C:/mvr_video/work/m.png');print(im.size)
