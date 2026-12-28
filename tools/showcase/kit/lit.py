"""lit.py <frames,..> <track.npz> <a> <b> <out.png>: a dark room, every spot taken from the moments it was lit best (colour = median of the brightest seven looks)"""
import sys,numpy as np
from scipy.ndimage import uniform_filter
sys.path.insert(0,'C:/mvr_2/tools/showcase/video')
from trk import frames
F=frames(sys.argv[1].split(','));T=np.load(sys.argv[2]);a,b=int(sys.argv[3]),int(sys.argv[4]);print({k:T[k].shape for k in T.files})
o=T['o'];d=o[(o[:,0]>a)&(o[:,0]<b)];I=[a]+d[:,0].astype(int).tolist();P=np.vstack([[0,0],np.cumsum(d[:,1:3],0)]).astype(int)
P=P-P.min(0);print('size',P.max(0)+[416,240]);W,H=P.max(0)+[416,240];L=np.cumsum([0]+[len(f) for f in F])
get=lambda i:np.asarray(F[np.searchsorted(L,i,'right')-1][i-L[np.searchsorted(L,i,'right')-1]])
Z=np.ones((240,416),np.uint8);Z[8:36,8:64]=0;Z[8:56,290:410]=0;Z[8:42,190:228]=0;N=7
B=np.full((N,H,W),-1,np.float32);C=np.zeros((N,H,W,3),np.uint8)
for i,(x,y) in list(zip(I,P))[::2]:
    f=get(i);l=uniform_filter(f.max(2).astype(np.float32),7);l[Z==0]=-1;s=(slice(y,y+240),slice(x,x+416));Bs=B[(slice(None),)+s];Cs=C[(slice(None),)+s];j=Bs.argmin(0);m=np.take_along_axis(Bs,j[None],0)[0];u=l>m
    yy,xx=np.nonzero(u);Bs[j[yy,xx],yy,xx]=l[yy,xx];Cs[j[yy,xx],yy,xx]=f[yy,xx]
o=np.median(C,0).astype(np.uint8);np.savez_compressed(sys.argv[5][:-4]+'.npz',m=o,p=P,i=np.array(I));from PIL import Image;Image.fromarray(o).save(sys.argv[5])
