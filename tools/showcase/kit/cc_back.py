"""Caliente Cavern: a drawn cave backdrop for the openings, where the video only has a smear of it behind the lava"""
import numpy as np
from scipy import ndimage as nd
from PIL import Image,ImageDraw
TONES=[(58,26,20),(74,34,24),(92,42,28),(112,52,33)]
def sheet(w,h,seed=5):
    """angular rock faces in four browns, the same all along the hall"""
    r=np.random.default_rng(seed);im=Image.new('RGB',(w,h),TONES[1]);d=ImageDraw.Draw(im)
    for x in range(-40,w+40,56):                             # far spires, from the floor up and from the ceiling down
        a=int(r.integers(26,44));t=int(r.integers(70,120));c=x+int(r.integers(-8,9))
        d.polygon([(c-a,h),(c-a//2,t+36),(c,t),(c+a//2,t+44),(c+a,h)],fill=TONES[0]);d.polygon([(c-a//2,t+36),(c,t),(c-2,t+64),(c-a//2+2,h)],fill=TONES[2])
        k=c+28;b=int(r.integers(18,32));u=int(r.integers(60,104))
        d.polygon([(k-b,0),(k+b,0),(k+b//2,u-26),(k,u),(k-b//2,u-34)],fill=TONES[2]);d.polygon([(k-b,0),(k-b//4,0),(k-3,u-30),(k-b//2,u-34)],fill=TONES[3]);d.polygon([(k+b//2,0),(k+b,0),(k+b//2,u-26)],fill=TONES[1])
    return np.asarray(im).astype(np.float32)
def paint(M,cells,reach=22,flat=7.):
    """paints the cells, then grows into the neighbours over everything smooth and brown, so pillars, bones and ledges keep their own edge"""
    h,w=M.shape[:2];B=sheet(w,h);seed=np.zeros((h,w),bool)
    for x0,y0,x1,y1 in cells:seed[y0*16:y1*16+16,x0*16:x1*16+16]=1
    l=M.sum(2)/3;g=nd.maximum_filter(l,3)-nd.minimum_filter(l,3);r,gr,b=M[...,0],M[...,1],M[...,2]
    ok=(g<flat*2)&(r<128)&(r>40)&(gr<66)&(nd.distance_transform_edt(~seed)<reach);m=seed.copy();m=nd.binary_propagation(seed,mask=ok|seed)
    m=nd.binary_closing(m,np.ones((3,3)))|seed;M[m]=B[m];return M
