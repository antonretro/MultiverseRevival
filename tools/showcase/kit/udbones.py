"""udbones.py: the three pictures of the Giant Dry Bones, cut out of the video's own frames (white bones on dark) and drawn in four flat greys -> yt/ud/art/g0,g1,g2.png"""
import numpy as np
from PIL import Image
from scipy import ndimage as nd
Y='C:/mvr_video/yt/ud/'
def cut(F,f,x,y,w,h,n,out=Y+'art/'):
    q=np.asarray(F[f][y:y+h,x:x+w]).astype(int);v=q.min(2);m=(v>110)&(q.max(2)-v<26);m=nd.binary_fill_holes(nd.binary_closing(m,np.ones((3,3)),iterations=2));l,k=nd.label(m)
    m=l==1+int(np.argmax(nd.sum(m,l,range(1,k+1))));m=nd.binary_dilation(m);g=np.select([v>205,v>150,v>95],[252,186,110],0).astype(np.uint8);r,c=np.where(m);Image.fromarray(np.dstack([g,g,g,(m*255).astype(np.uint8)])[r.min():r.max()+1,c.min():c.max()+1]).save(out+n+'.png')
if __name__=='__main__':
    A=np.load(Y+'a.npy',mmap_mode='r');B=np.load(Y+'b.npy',mmap_mode='r')
    cut(A,370,26,138,58,62,'g0');cut(B,112,170,146,50,64,'g1');cut(B,232,176,170,52,42,'g2')
