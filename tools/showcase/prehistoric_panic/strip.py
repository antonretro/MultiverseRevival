import sys,numpy as np
from PIL import Image,ImageDraw
F=np.load('C:/mvr_video/work/pp/f.npy',mmap_mode='r');P=np.load('C:/mvr_video/work/pp/pos.npy')
def strip(a,b,st,x0,y0,x1,y1,z,cols,out='C:/mvr_video/work/m.png'):
    I=range(a,b,st);w,h=(x1-x0)*z,(y1-y0)*z;o=Image.new('RGB',(cols*(w+4),((len(I)+cols-1)//cols)*(h+14)));d=ImageDraw.Draw(o)
    for n,i in enumerate(I):
        q=Image.fromarray(np.asarray(F[i])).crop((x0-P[i,0],y0-P[i,1],x1-P[i,0],y1-P[i,1])).resize((w,h),0);p=(n%cols*(w+4),n//cols*(h+14));o.paste(q,(p[0],p[1]+12));d.text(p,str(i),fill='yellow')
    o.save(out);print(o.size)
if __name__=='__main__':strip(*map(int,sys.argv[1:]))
