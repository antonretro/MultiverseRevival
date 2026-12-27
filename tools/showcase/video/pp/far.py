"""far.py: the backdrops. day.npy: hills and clouds behind the goal and the bonus room; only pixels in one of the backdrop's flat colours count,
the most frequent one wins, small holes are filled from around"""
import numpy as np
from PIL import Image
from scipy import ndimage as nd
F=[np.load(f'pp/f{k}.npy',mmap_mode='r') for k in(0,1)];t=np.load('pp/mE.npz');R=np.load('pp/reb.npz')['R'];W=512
C=np.array([[21,46,72],[216,228,232],[167,183,193],[120,120,157],[77,77,107],[62,58,86],[46,44,68]],float)
def lab(a):d=np.abs(a[...,None,:]-C).max(3);return np.where(d.min(2)<14,d.argmin(2),-1)
V=np.zeros((len(C),240,W),np.float32)
def add(a,off,w=1.,mask=None):
    k=lab(a.astype(float))
    if mask is not None:k=np.where(mask,-1,k)
    x=(np.arange(416)+off)%W
    for i in range(len(C)):V[i][:,x]+=w*(k==i)
hud=np.zeros((240,416),bool);hud[10:42,10:66]=True;hud[8:60,290:408]=True;hud[8:42,190:228]=True
c0={}
for i,p in zip(t['i'].tolist(),t['p'][:,0].tolist()):c0.setdefault(int(p),[]).append(i)
for c,I in c0.items():
    a=np.median(np.stack([F[1][i-1080] for i in I[:9]]),0);m=hud.copy();m[206:]=True
    for x0,x1,y0 in((28,78,150),(92,114,140),(184,200,70),(296,314,170),(280,330,140),(330,352,150),(364,384,50),(394,414,50),(0,120,196)):m[y0:,max(0,x0-c):max(0,x1-c)]=True
    add(a,round(c*.5),3 if len(I)>4 else 1,m)
m=hud.copy();m[206:]=True;m[46:185,30:210]=True;m[40:200,236:410]=False
b=R.copy();add(b,248,4,m)
k=V.argmax(0);n=V.max(0);known=n>0
print('unknown',round(1-known[:206].mean(),3),'columns never seen',np.nonzero(~known[60:200].any(0))[0][[0,-1]] if (~known[60:200].any(0)).any() else None)
d=nd.distance_transform_edt(~known,return_distances=False,return_indices=True);k=k[tuple(d)]
o=C[k];np.save('pp/day.npy',o);v=np.where(known[...,None],o,np.array([255,0,255]));Image.fromarray(np.vstack([v,o]).astype(np.uint8)).resize((1536,1440),0).save('pp/day.png')
def mode(k,r):return np.stack([nd.uniform_filter((k==i).astype(np.float32),2*r+1,mode='nearest') for i in range(len(C))]).argmax(0)
def crumbs(k,n,r=3):
    m=mode(k,r)
    for i in range(len(C)):
        lb,c=nd.label(k==i,np.ones((3,3)));s=nd.sum(k==i,lb,range(1,c+1));q=np.isin(lb,1+np.nonzero(s<n)[0]);k=np.where(q,m,k)
    return k
Y,X=np.mgrid[:240,:W]
sky=(k==0);lb,c=nd.label(sky);big=lb==lb[2,200];k=np.where(sky&~big&(Y<150),1,k)          # dark arcs inside the clouds
k=np.where((X>=449)&(X<458)&(Y>=45)&(Y<72),np.where(X<449+(Y-45)/3,1,0),k)
for x0,x1,y0,y1 in((4,82,146,206),(272,300,130,206),(334,384,140,206),(446,470,110,206),(0,24,82,140)):
    q=k.copy()
    for _ in range(4):q=np.where((X>=x0)&(X<x1)&(Y>=y0)&(Y<y1),mode(q,2),q)
    k=q
k=np.where((X>=492)&(Y>=80)&(k<3),3,k);k=np.where((X>=497)&(Y<80)&(k>2),0,k);k=np.where((X>=484)&(X<500)&(Y>=60)&(Y<92)&(k==2),1,k)
k=np.where((X>=300)&(X<326)&(Y>=170)&(k==0),6,k)
top=lambda x:33+np.abs(x-420)**1.7/16+(x<388)*8                                   # the big cloud's top was behind the numbers
k=np.where((X>=386)&(X<449)&(Y>=30)&(Y<62),np.where(Y<top(X),0,np.where(Y<top(X)+3,2,1)),k)
k=crumbs(k,14);k=crumbs(k,14);k[206:]=k[205]
for y in range(206,240):k[y]=np.where(k[205]>=3,6,k[205])
for x in(12,18):k[52:57,x-1:x+1]=0                                             # the little cloud's eyes
for x in(202,207):k[84:89,x:x+2]=0
o=C[k];np.save('pp/day.npy',o);Image.fromarray(o.astype(np.uint8)).resize((1536,720),0).save('pp/day.png')
