"""cells of a Prehistoric map: S solid, s ledge you can jump through, . nothing"""
import numpy as np
def classes(M,ref=None):
    h,w=M.shape[0]//16,M.shape[1]//16;m=M[:h*16,:w*16].astype(int);r,g,b=m[...,0],m[...,1],m[...,2]
    tan=(abs(r-160)<34)&(abs(g-115)<34)&(abs(b-80)<36)&(r>g+25)&(g>b+12)&(r>132);brown=(abs(r-112)<22)&(abs(g-80)<22)&(b<70)&(r>g+15);gr=(g>150)&(r<70)&(b<60)
    f=lambda k:k.reshape(h,16,w,16).transpose(0,2,1,3);T=f(tan).mean((2,3));B=f(brown).mean((2,3));G=f(gr)
    top=G[:,:,:7].mean((2,3));C=np.full((h,w),'.')
    C[T>.12]='S';C[(C!='S')&(top>.35)&(B>.12)]='s';return C,T,B
