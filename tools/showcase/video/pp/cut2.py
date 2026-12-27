"""cut2.py: the mountain layer from all outdoor frames, then the sheet's pieces with clean edges -> pp/pieces.pkl"""
import numpy as np,pickle
from PIL import Image
from scipy import ndimage as nd
F=[np.load(f'pp/f{k}.npy',mmap_mode='r') for k in(0,1)];t=np.load('pp/mE.npz');P={int(i):int(p) for i,p in zip(t['i'],t['p'][:,0])};R=np.load('pp/reb.npz')['R']
S=[];C={}
for i,c in P.items():C.setdefault(c,[]).append(i)
for c,I in C.items():
    a=np.full((240,512,3),np.nan,np.float32);f=np.median(np.stack([F[1][i-1080] for i in I[:12]]).astype(np.float32),0);f[8:40,8:64]=np.nan;f[8:60,290:410]=np.nan;f[8:42,190:228]=np.nan;x=(np.arange(416)+round(c*.5+.3))%512;a[:,x]=f;S+=[a]*(3 if len(I)>5 else 1)
x=(np.arange(416)+248)%512;a=np.full((240,512,3),np.nan,np.float32);r=R.copy();r[:,:264]=np.nan;r[8:60]=np.where(np.arange(416)[None,:,None]>=290,np.nan,r[8:60]);a[:,x]=r;a[50:200,(np.arange(264,400)+248)%512]=np.nan;S+=[a]*2
L=np.nanmedian(np.stack(S),0);print('unknown',np.isnan(L).any(2).mean());L=np.nan_to_num(L);np.save('pp/layer.npy',L);Image.fromarray(L.astype(np.uint8)).resize((1024,480),0).save('pp/layer.png')
B=L[:,x];D=np.abs(R-B).max(2);m=D>26
def cut(x,y,w,h,holes=60):
    k=m[y:y+h,x:x+w].copy();lb,n=nd.label(~k);s=nd.sum(~k,lb,range(1,n+1))
    for i,q in enumerate(s):
        if q<holes:k[lb==i+1]=True
    lb,n=nd.label(k,np.ones((3,3)));s=nd.sum(k,lb,range(1,n+1))
    for i,q in enumerate(s):
        if q<5:k[lb==i+1]=False
    return np.dstack([R[y:y+h,x:x+w],k*255.]).astype(np.float32)
X,Y=32,48;G=dict(g1=cut(X,Y,96,32),g2=cut(X,Y+32,96,32),f1=cut(X+96,Y,32,32),f2=cut(X+96,Y+32,32,32),f3=cut(X+96,Y+64,32,32),semi=cut(X+128,Y,48,32),grad=cut(X+128,Y+32,48,32),rockend=cut(X+128,Y+64,48,32),rock=cut(X+128,Y+96,32,32),cane=cut(X,Y+64,48,16),snow=cut(X,Y+80,48,16),burr=cut(X+48,Y+80,16,16),tree=cut(X+64,Y+64,32,48),arrow=cut(X+96,Y+96,16,16),corner=cut(X+112,Y+96,16,16),dots=cut(X,Y+112,128,16,1),flakes=cut(X+176,Y+64,32,32,1),green=cut(X+208,Y+16,32,48),red=cut(X+208,Y+64,32,32),goomba1=cut(266,56,24,24),goomba2=cut(290,56,24,24))
pickle.dump(G,open('pp/pieces.pkl','wb'))
o=Image.new('RGBA',(1500,900),(255,0,255,255));px=py=8;row=0
for n,p in G.items():
    q=Image.fromarray(np.clip(p,0,255).astype(np.uint8)).resize((p.shape[1]*5,p.shape[0]*5),0)
    if px+q.width>1490:px=8;py+=row+10;row=0
    o.paste(q,(px,py),q);px+=q.width+12;row=max(row,q.height)
o.convert('RGB').save('pp/pieces.png')
