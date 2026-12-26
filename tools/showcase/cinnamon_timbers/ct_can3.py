import numpy as np
from scipy import ndimage as nd
from PIL import Image
from ct_can import ML,MT,W
z=np.load('canopy.npz');full=z['p'];ox,oy=int(z['ox']),int(z['oy']);FL=np.array([190,98,53])
u0,u1=35,128                                     # the single piece inside the wide stack (measured from the copy at tile 60)
p=full[:, u0-ox:u1-ox].copy();top=-18;p=p[top-oy:]
m=p[...,3]>0;H,Wd=m.shape
for x,s in((0,1),(1,1),(Wd-1,-1),(Wd-2,-1)):
    ys=np.where(m[:,x])[0]
    if len(ys):lo=10-top;p[lo:ys.max()+1,x,:3]=(18,13,11);p[:lo,x,:3]=FL;p[:ys.max()+1,x,3]=255
np.savez('canopy1.npz',p=p,ox=u0,oy=top);h,w=30,131
