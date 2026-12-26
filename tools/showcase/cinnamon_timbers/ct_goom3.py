import numpy as np,scipy.ndimage as nd
from PIL import Image
from ct_trim import pal
A=np.load('goom.npz')['A'];bg=np.median(A[8:16,:2].reshape(-1,3),0)
m=np.abs(A-bg).sum(2)>44;m[:7]=0;m[18:]=0;g=(A[...,1]>A[...,0]+15)&(A[...,1]>A[...,2]+15);m&=~g
m[:,:4]=0;m[:,20:]=0;m[16:,17:]=0;m=nd.binary_fill_holes(nd.binary_opening(np.pad(m,1),iterations=1)[1:-1,1:-1])
for x in range(22):
    if m[:,x].sum()<5:m[:,x]=0
L_=A@np.array([.3,.59,.11]);B=np.clip((A-A.mean((0,1)))*1.0+A.mean((0,1)),0,255);Bl=nd.gaussian_filter(A,(.9,.9,0));B=np.clip(A+.9*(A-Bl),0,255)
q=np.dstack([B,m*255.]);q=pal(q,11);l=q[...,:3]@np.array([.3,.59,.11]);q[(l>196)&(q[...,2]>186)&m,:3]=(248,244,236);q[(l<52)&m,:3]=(16,8,8)
out=np.pad(q,((1,1),(1,1),(0,0)));mm=out[...,3]>0;ring=nd.binary_dilation(mm)&~mm;out[ring]=(16,8,8,255)
ys,xs=np.where(out[...,3]>0);out=out[ys.min():ys.max()+1,xs.min():xs.max()+1][:,::-1];print('body',out.shape)
src=np.asarray(Image.open('C:/mvr_video/dz/Resources/GameThemes/YoshiIsland/Sprite/E_Goomba.png').convert('RGBA')).astype(float);dst=src.copy()
r,gr,b,al=[src[...,i] for i in range(4)];red=(al>0)&(r>gr+70)&(gr<60)&(b<60)
def shoe(a,red):a=a.copy();v=a[red][:,0:1]/255;a[red,:3]=np.where(v>.7,(28,176,44),np.where(v>.45,(14,120,34),(8,78,26)));return a
dst=shoe(dst,red)
for x0,y0,x1,y1 in[(2,2,18,20),(31,0,48,20),(61,1,79,20),(89,2,109,20),(120,2,138,21),(152,2,168,21)]:
    f=src[y0:y1,x0:x1];rd=red[y0:y1,x0:x1];rd=rd&(np.arange(len(f))[:,None]>9);core=rd|((f[...,:3].min(2)>225)&(f[...,3]>0)&nd.binary_dilation(rd))
    dark=(f[...,3]>0)&(f[...,:3].sum(2)<40);sh=core|(dark&nd.binary_dilation(core,np.ones((3,3))));belly=(f[...,3]>0)&~dark&~core;by=np.where(belly.any(1))[0].max()
    cx=int(round(np.where(belly[:12])[1].mean()));n=np.zeros_like(f);h,w=out.shape[:2];ox=min(max(0,cx-w//2),x1-x0-w) if w<=x1-x0 else 0;oy=by+2-h
    for y in range(h):
        for x in range(w):
            if out[y,x,3]>0 and 0<=oy+y<n.shape[0] and ox+x<n.shape[1]:n[oy+y,ox+x]=out[y,x]
    s=shoe(f,red[y0:y1,x0:x1]);n[sh]=s[sh];dst[y0:y1,x0:x1]=n
Image.fromarray(np.clip(dst+.5,0,255).astype(np.uint8),'RGBA').save('C:/mvr_video/out/YoshiIsland DEMO2/Sprite/E_Goomba_Cinnamon.png')
o=Image.new('RGB',(172*8,64*8),(90,60,45));t=Image.open('C:/mvr_video/out/YoshiIsland DEMO2/Sprite/E_Goomba_Cinnamon.png').crop((0,0,172,64)).resize(o.size,0);o.paste(t,(0,0),t);o.save('m.png')
