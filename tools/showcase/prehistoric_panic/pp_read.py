"""Prehistoric Panic: first reading of the map, one letter per tile. # light rock  g light rock with grass  w brown wall  t wall with a grass top  / partly wall  . sky"""
import numpy as np
from PIL import Image
OX,OY=28,0
W=np.asarray(Image.open('C:/mvr_video/work/pp/world.png')).astype(int);C=np.array([0,9,9,3])[np.load('C:/mvr_video/work/pp/kind.npy')]
def cls(p):
    r,g,b=p[...,0],p[...,1],p[...,2]
    light=(r>128)&(r-b>30)&(g>90)&(r-g<60)&(r<235)&(g<200)
    dark=(np.abs(r-112)<22)&(np.abs(g-84)<20)&(np.abs(b-54)<22)
    grass=(g>110)&(r<40)&(b<40)&(g-b>100)&((g>165)|(g<140))|((g>150)&(r<30)&(b<20))
    bg=(np.abs(r-5)<14)&(np.abs(g-146)<10)&(np.abs(b-31)<14)|((r>220)&(np.abs(g-190)<16)&(np.abs(b-186)<20))
    return light.mean(),dark.mean(),grass.mean(),bg.mean()
if __name__=='__main__':
    H=25;N=(1314-OX)//16+1
    print('   '+''.join(str(i//10)if i%10==0 else ' ' for i in range(N)));print('   '+''.join(str(i%10) for i in range(N)))
    for y in range(H):
        s=''
        for x in range(N):
            a=W[OY+y*16:OY+y*16+16,OX+x*16:OX+x*16+16];c=C[OY+y*16:OY+y*16+16,OX+x*16:OX+x*16+16]
            if a.shape[1]<8 or (c>2).mean()<.6:s+=' ';continue
            l,d,g,b=cls(a)
            s+='#' if l>.55 else 'g' if l>.2 and g>.1 else 't' if g>.15 and d>.25 else 'w' if d>.75 else '/' if d>.2 else 'G' if g>.3 else '.' if b>.5 else '?'
        print(f'{y:2d} '+s)
