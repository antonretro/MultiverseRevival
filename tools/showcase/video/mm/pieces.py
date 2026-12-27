"""cut the author's tiles, decorations and creatures out of his tile room (all with real see-through parts)"""
import numpy as np,pickle
from PIL import Image
from scipy import ndimage as nd
s=np.load('mm/sheet.npy').astype(np.float32);bgq=np.load('mm/bgq.npy')
T=s[160:176,160:176]
def bgl(p):r,g,b=p[...,0],p[...,1],p[...,2];return (b-r>7)&(b-g>9)&(p.max(2)<68)&(p.sum(2)>22)&(r-g<6)&~((r>g+7))
def cut(x,y,w,h):return s[y:y+h,x:x+w].copy()
G={}
# ground: dark see-through middle -> the fill pattern
g=cut(80,64,96,32);m=nd.binary_opening(bgl(g)|((g.sum(2)<70)&(g.sum(2)>20)&(g[...,2]>g[...,0]+8)),np.ones((2,2)));yy,xx=np.mgrid[:32,:96];g=np.where(m[...,None],T[yy%16,xx%16],g);G['g']=g
r=cut(176,64,96,32);o=bgl(r)&(r[...,1]<34);lb,n=nd.label(o);keep=np.zeros_like(o);D=r[:32,:32]
for i in range(1,n+1):
    k=lb==i;ys,xs=np.nonzero(k)
    if k.sum()>5 and (xs.min()<32 and (0 in ys or 31 in ys or 0 in xs)or k[0,32:48].any() or k[31,32:48].any() or k[:16,63].any() or k[16:,48].any() or k[0,64:].any() or k[31,64:].any()):keep|=k
G['r']=np.dstack([r,~keep*255.])
def free(x,y,w,h,thr=20):
    p=cut(x,y,w,h);r_,g_,b_=p[...,0],p[...,1],p[...,2];bg=bgl(p)|((p.sum(2)<62)&(b_>r_+6)&(p.sum(2)>15));lb,n=nd.label(bg);k=np.zeros_like(bg);rim=set(lb[0])|set(lb[-1])|set(lb[:,0])|set(lb[:,-1])
    for i in rim-{0}:k|=lb==i
    for i in range(1,n+1):
        if (lb==i).sum()>9:k|=lb==i
    return np.dstack([p,~k*255.])
G['sw1']=free(80,112,16,16);G['sw2']=free(96,96,32,32);G['sw3']=free(128,112,48,16);G['dots']=np.dstack([cut(160,144,16,16),(np.abs(cut(160,144,16,16)-np.array([67,69,94.])).sum(2)>14)*255.])
for n,(x,y,w,h) in dict(coil=(288,64,16,16),half=(311,72,25,24),near=(295,96,41,16),open=(272,112,64,16)).items():G[n]=free(x,y,w,h)
rock=np.array([67,69,94.])
def onrock(x,y,w,h):
    p=cut(x,y,w,h);bg=np.abs(p-rock).sum(2)<16;lb,n=nd.label(bg);k=np.zeros_like(bg)
    for i in (set(lb[0])|set(lb[-1])|set(lb[:,0])|set(lb[:,-1]))-{0}:k|=lb==i
    return np.dstack([p,~k*255.])
G['bud']=onrock(80,128,32,32);G['budopen']=onrock(112,144,48,16)
for c,x0 in(('b',208),('o',272)):
    for i in range(4):G[f'{c}{i}']=free(x0+i*16,136,16,24)
    G[c+'4']=free(x0,160,16,16);G[c+'5']=free(x0+16,160,16,16)
for i in range(3):G[f'star{i}']=free(80+i*16,160,16,16)
G['tr0']=free(128,160,16,16);G['tr1']=free(144,160,16,16)
for n,p in G.items():                                             # crumbs of the room around a piece go
    if n in('g','r','dots'):continue
    k=p[...,3]>127;lb,m=nd.label(k,np.ones((3,3)))
    for i in range(1,m+1):
        q=lb==i
        if q.sum()<14 and (n[:4]!='star' and n[:2]!='tr' and p[q][:,:3].max(1).mean()<110 or q.sum()<4 and p[q][:,:3].max()<100):p[q]=0
for n in('b5','o5','b4','o4','b1','b2'):
    p=G[n];k=(p[...,:3].max(2)<70)&(p[...,:3].sum(2)>24);p[k]=0
g=np.dstack([G['g'],np.full((32,96),255.)]);
for y,x in((0,0),(0,31),(31,0),(31,31)):g[y,x,3]=0
G['g']=g
pickle.dump(G,open('mm/pieces.pkl','wb'))
o=np.zeros((230,420,3))+np.array([90,130,90]);x=y=mh=2
for n,p in G.items():
    h,w=p.shape[:2]
    if x+w>418:x=2;y+=mh+3;mh=0
    k=(p[...,3:4]>127) if p.shape[2]==4 else np.ones((h,w,1),bool);o[y:y+h,x:x+w]=np.where(k,p[...,:3],o[y:y+h,x:x+w]);x+=w+3;mh=max(mh,h)
Image.fromarray(np.clip(o*1.15,0,255).astype(np.uint8)[:y+mh+3]).resize((1680,(y+mh+3)*4),0).save('mm/pc.png')
