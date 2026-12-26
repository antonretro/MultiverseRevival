import numpy as np
from scipy import ndimage as nd
from PIL import Image
W=np.asarray(Image.open('sharp_world.png')).astype(int)
def can(X,Y,fx,fy,ml=30,mr=22,h=66,w=61):
    u=np.arange(-ml,w+mr);v=np.arange(0,h);wx=X+(w-1-u if fx else u);wy=Y+(h-1-v if fy else v);o=np.full((h,len(u),3),-1);a=(wy>=0)&(wy<240);b=(wx>=0)&(wx<2752);yy,xx=np.meshgrid(np.where(a)[0],np.where(b)[0],indexing='ij');o[yy,xx]=W[wy[yy],wx[xx]];return o
S=np.stack([can(509,0,1,0),can(2573,0,1,0),can(1196,0,0,0),can(757,0,1,0),can(517,174,1,1)]);n=len(S)
V=S[...,0]>=0;ref=S[0];col=S[0].astype(float)
for y in range(66):
    for x in range(S.shape[2]):
        g=[S[k,y,x] for k in range(n) if V[k,y,x] and np.abs(S[k,y,x]-ref[y,x]).sum()<60];col[y,x]=np.mean(g,0) if g else ref[y,x]
r,g,b=col[...,0],col[...,1],col[...,2];lum=col.sum(2)
b2=(r>88)&(r-g>26)&(g-b>8)&(r<245)&(b<108)&~((r>200)&(g<130)&(b<45)&(g<92));sky=(r>205)&(g<125)
b2&=~sky;lab,q=nd.label(nd.binary_opening(np.pad(b2,2,mode='edge'),iterations=1)[2:-2,2:-2]);f=lab==lab[6,45];f=nd.binary_fill_holes(f)
near=nd.binary_dilation(f,np.ones((3,3)),iterations=4)&(lum<92);line=nd.binary_dilation(f,iterations=2);al=nd.binary_fill_holes(f|near|line);al=nd.binary_opening(np.pad(al,3,mode='edge'),np.ones((3,3)))[3:-3,3:-3]
c=col.copy();e=al&~f;c[e&(lum>120)]=(18,13,11);FL=np.array([190,98,53.]);c[(np.abs(c-FL).sum(2)<20)]=FL
from ct_trim import pal
p=pal(np.dstack([c,al*255.]),12);ys,xs=np.where(al);x0,x1=xs.min(),xs.max()+1;p=p[:,x0:x1]
np.savez('cluster1.npz',p=p,ox=x0-30);print(p.shape,x0-30)
im=Image.new('RGB',(1200,420),(60,90,200));t=Image.fromarray(np.clip(p+.5,0,255).astype(np.uint8),'RGBA');t=t.resize((t.width*6,t.height*6),0);im.paste(t,(0,0),t);im.paste(Image.fromarray(ref.clip(0).astype(np.uint8)).resize((113*5,330),0),(620,0));im.save('clus.png')
