import sys,numpy as np
from PIL import Image,ImageDraw
def show(n,x0,y0,w,h,out,ox,oy,z=3):
    """cells x0.. of the map whose cell 0 starts at pixel ox,oy"""
    f=np.load(f'sp/m{n}.npz');r,c=f['r'],f['c'];g=np.zeros((h*16,w*16));k=np.zeros((h*16,w*16),bool)
    for y in range(h*16):
        Y=y0*16+y+oy
        if 0<=Y<r.shape[0]:
            xs=np.arange(w*16)+x0*16+ox;m=(xs>=0)&(xs<r.shape[1]);g[y,m]=r[Y,xs[m]];k[y,m]=c[Y,xs[m]]>0
    q=np.dstack([np.where(k,30+g*170,70),30+g*170*k,30+g*170*k]).astype(np.uint8);I=Image.fromarray(q).resize((w*16*z,h*16*z),0);d=ImageDraw.Draw(I)
    for x in range(w):d.line((x*16*z,0,x*16*z,h*16*z),fill=(0,150,0));d.text((x*16*z+2,0),str(x0+x),fill=(255,255,0))
    for y in range(h):d.line((0,y*16*z,w*16*z,y*16*z),fill=(0,150,0));d.text((1,y*16*z+10),str(y0+y),fill=(0,255,255))
    I.save(out)
if __name__=='__main__':a=sys.argv;show(a[1],*map(int,a[2:6]),a[6],int(a[7]),int(a[8]))
