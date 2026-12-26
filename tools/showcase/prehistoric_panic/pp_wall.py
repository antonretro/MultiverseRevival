"""brown walls: per cell full / one of four half cells, and which outlines are drawn"""
import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np
from PIL import Image,ImageDraw
from pp_read import W,C,OX
import pp_layout as L
from pp_tex import cells
TEX=np.load("C:/mvr_video/work/pp/ref.npy")[0]
Y,X=np.mgrid[0:16,0:16]
TRI={'F':np.ones((16,16),bool),'a':X+Y>=15,'b':Y>=X,'c':X>=Y,'d':X+Y<=15}      # a: lower right half, b: lower left, c: upper right, d: upper left
def look(x,y):
    a=W[y*16:y*16+16,OX+x*16:OX+x*16+16];c=C[y*16:y*16+16,OX+x*16:OX+x*16+16]
    if a.shape!=(16,16,3) or (c>2).mean()<.7:return None
    m=np.abs(a-TEX).sum(2)<60;return a,m
if __name__=='__main__':
    R={}
    for y in range(L.H):
        s=''
        for x in range(L.W):
            if (x,y) in L.g:s+='#';continue
            q=look(x,y)
            if q is None:s+=' ';continue
            a,m=q;f=m.mean()
            if f<.2:s+='.';continue
            if f>.72:s+='F';R[x,y]='F';continue
            best=max('abcd',key=lambda k:m[TRI[k]].mean()-m[~TRI[k]].mean());sc=m[TRI[best]].mean()-m[~TRI[best]].mean()
            s+=best if sc>.55 else '?'
            R[x,y]=best if sc>.55 else '?'
        print(f'{y:2d} '+s)
    im=Image.open('C:/mvr_video/work/prehist_world.png').crop((OX,0,OX+1286,400)).resize((2572,800),0);d=ImageDraw.Draw(im)
    for x in range(0,81):d.line((x*32,0,x*32,800),fill=(255,0,255) if x%10==0 else (90,90,120))
    for y in range(26):d.line((0,y*32,2572,y*32),fill=(255,0,255) if y%10==0 else (90,90,120))
    im.save('pp/grid.png');im.crop((520,0,1700,800)).save('m.png')
