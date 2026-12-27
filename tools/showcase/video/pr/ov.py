import sys;sys.path.insert(0,'.')
import numpy as np
from cls import *
from scipy import ndimage as nd
from PIL import Image,ImageDraw
def auto(M):
    C,T,B=classes(M);S=T>.16;h,w=S.shape
    n=nd.convolve(S.astype(int),np.array([[0,1,0],[1,0,1],[0,1,0]]),mode='nearest');bl=nd.binary_opening(np.pad(S,2,mode='edge'),np.ones((2,2)))[2:-2,2:-2];S=bl
    m=M[:h*16,:w*16].astype(int);g=(m[...,1]>150)&(m[...,0]<70)&(m[...,2]<70)|(m[...,1]>90)&(m[...,1]<115)&(m[...,0]<12)&(m[...,2]<12);G=g.reshape(h,16,w,16).mean((1,3))
    for _ in range(3):
        near=nd.binary_dilation(S);S=S|((G>.3)&(B<.1)&near&(C!='s'))
    S=nd.binary_closing(np.pad(S,2,mode='edge'),np.ones((1,2)))[2:-2,2:-2]|S
    L=(C=='s')&~S;run=np.zeros_like(L)
    for y in range(h):
        x=0
        while x<w:
            if L[y,x]:
                e=x
                while e<w and L[y,e]:e+=1
                if e-x>=2:run[y,x:e]=1
                x=e
            else:x+=1
    return S,run
def draw(M,S,L,o,z=2,x0=0,x1=None,rows=1):
    h,w=S.shape;x1=x1 or w;n=(x1-x0+rows-1)//rows;W=Image.new('RGB',(n*16*z,rows*(h*16*z+14)));d=ImageDraw.Draw(W,'RGBA')
    for k in range(rows):
        a=x0+k*n;q=M[:h*16,a*16:min(x1,a+n)*16];oy=k*(h*16*z+14)+14;W.paste(Image.fromarray(q).resize((q.shape[1]*z,q.shape[0]*z),0),(0,oy))
        for x in range(a,min(a+n,x1,w)):
            if x%2==0:d.text(((x-a)*16*z,oy-13),str(x),fill='white')
            for y in range(h):
                X,Y=(x-a)*16*z,oy+y*16*z;e=16*z-1
                if S[y,x]:d.rectangle((X,Y,X+e,Y+e),fill=(255,0,255,90))
                elif L[y,x]:d.rectangle((X,Y,X+e,Y+5),fill=(255,255,0,255))
                d.rectangle((X,Y,X+e,Y+e),outline=(0,0,0,60))
        for y in range(h):d.text((1,oy+y*16*z+8),str(y),fill='yellow')
    W.save(o)
if __name__=='__main__':
    M=np.load(sys.argv[1]+'.npz')['m'][...,:3];h=-(-M.shape[0]//16);M=np.pad(M,((0,h*16-M.shape[0] if h*16-M.shape[0]<8 else 0),(0,-M.shape[1]%16),(0,0)),mode='edge');S,L=auto(M);draw(M,S,L,sys.argv[2],2,int(sys.argv[3]),int(sys.argv[4]),int(sys.argv[5]))
