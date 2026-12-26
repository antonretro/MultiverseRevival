import numpy as np,ct_layout as L,pickle
from scipy import ndimage as nd
from PIL import Image,ImageDraw
W=np.asarray(Image.open('sharp_world.png')).astype(int);M=np.asarray(Image.open('model_raw.png')).astype(int);BG=np.load('bg_final.npz')
sky=np.concatenate([BG['a'][36:112].reshape(-1,4),BG['b'][:142].reshape(-1,4),BG['c'][:182].reshape(-1,4)]);sky=np.unique(sky[sky[:,3]>0][:,:3]//6,axis=0)*6+3
_n=min(W.shape[1],M.shape[1]);W=W[:,:_n];M=M[:,:_n]
blue=np.abs(M-[60,90,200]).sum(2)<4
def cut(bx,pad=.25,bark=False):
    x0,x1,y0,y1=[int(round(v*16)) for v in (max(0,bx[0]-pad),bx[1]+pad,max(0,bx[2]-pad),min(15,bx[3]+pad))]
    w=W[y0:y1,x0:x1];m=M[y0:y1,x0:x1];bl=blue[y0:y1,x0:x1]
    d=np.abs(w-m).sum(2);ds=np.min(np.abs(w[:,:,None]-sky[None,None]).sum(3),2)
    a=np.where(bl,ds>42,d>75);blk=w.sum(2)<70;a|=blk&(m.sum(2)>95)|(bl&blk)
    a=nd.binary_closing(np.pad(a,3),iterations=2)[3:-3,3:-3]|a;a=nd.binary_fill_holes(a);a=nd.binary_opening(a,iterations=2)
    if bark:      # bark leaves / curls: only their own colours and the outline
        r,gg,b=w[...,0],w[...,1],w[...,2];ok=((r>75)&(r-gg>28)&(gg>b)&(r<236)&(b<110)&~((r>205)&(gg<110)))|blk|((r>200)&(gg>120)&(gg<175)&(b<60))
        ok=nd.binary_closing(np.pad(ok,2),iterations=1)[2:-2,2:-2];a&=ok;a=nd.binary_opening(a,iterations=1)
    lab,n=nd.label(a);
    if n:
        s=nd.sum(a,lab,range(1,n+1));k=1+int(np.argmax(s));a=lab==k
    return x0,y0,np.dstack([w,a*255]).astype(np.uint8)
BARK={1,2,3,4,5,6,7,9,13,14,16,17,18,19,21,31,33,34,35,41,42,45,46,52,53,54,58}
if __name__=='__main__':
    im=Image.new('RGB',(1500,1000),(60,90,200));d=ImageDraw.Draw(im);x=y=h=0
    for k,b in enumerate(L.decor):
        if b[1]>103 and b[0]<140:continue
        x0,y0,p=cut(b,bark=k in BARK);t=Image.fromarray(p,'RGBA').resize((p.shape[1]*2,p.shape[0]*2),0)
        if x+t.width>1500:x=0;y+=h+14;h=0
        im.paste(t,(x,y),t);d.text((x,y+t.height),f'{k}:{b[0]:.0f},{b[2]:.0f}',fill='white');x+=t.width+4;h=max(h,t.height)
    im.save('decor.png')
