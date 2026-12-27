import numpy as np
from PIL import Image
from scipy import ndimage as nd
u=np.load('mm/bgu.npy').copy();H,W=240,512;F=np.array((6,10,23.));C1=np.array((20,17,44.));C2=np.array((27.5,24,57.))
yy,xx=np.mgrid[:H,:W];col=np.median(u[3:13],0);col[60:106]=F;col[425:512]=F;col[185:215]=np.median(u[60:90,185:215],0)
for x0 in(41,455):col[x0:x0+18]=np.median(u[4:13],0)[344:362]
col[408-6:408+8]=np.median(u[70:96],0)[402:416]
disc=lambda x,y,r:(xx-x)**2+(yy-y)**2<=r*r
def put(m,c):u[m]=np.broadcast_to(c,u.shape)[m]
box=lambda x0,y0,x1,y1:(xx>=x0)&(xx<x1)&(yy>=y0)&(yy<y1)
COL=np.broadcast_to(col,u.shape)
for b in((0,13,66,40),(186,13,232,46),(286,13,456,62),(334,62,362,118),(366,92,402,120),(402,60,416,100),(455,13,512,72)):m=box(*b);put(m,COL)
c1=disc(493.5,67.5,16)|box(472,66,512,130)|disc(383.5,112.5,14.5)|box(362,117,372,146)|disc(371,122,12)|disc(398,127,15.5)|box(366,120,404,132)|box(367,132,385,178)|box(334,146,344,176)|(disc(334,146,16)&box(334,0,344,240))|disc(443,113,14)|disc(452,97,12.5)|box(434,112,512,166)
tr=box(455,60,473,130)&False
q=box(366,92,402,146)|box(366,132,386,178)|box(334,112,344,178)|box(430,84,456,166)|box(471,60,512,166);old=u.copy();put(q&~c1&(yy<130),COL);put(q&c1,C1)
put(box(455,60,473,128),COL);put(box(344,112,361,177),COL)
a=old[112:160,130:210];b=old[128:176,434:514]                                       # the same cloud, 304 right and 16 down
print('same cloud?',np.corrcoef(a[10:40,6:40].sum(2).ravel(),b[10:40,6:40].sum(2).ravel())[0,1])
s=np.zeros_like(u);v=np.zeros((H,W),bool);s[128:178,436:512]=old[112:162,132:208];v[128:178,436:512]=True
l=s.sum(2);inside=v&(np.abs(s-C2).sum(2)<16);edge=v&nd.binary_dilation(inside,iterations=7)&(l<78)&~inside&(yy>126);np.putmask(edge,(yy>166),False)
print('piece',edge.sum());put(edge|(inside&(yy<166)),s)
u[204:240,384:462]=np.where((np.abs(u[204:240,384:462]-C2).sum(2)<30)[...,None]|(u[204:240,384:462].sum(2)<60)[...,None],u[204:240,384:462],C2)
u[0:2]=u[2];u[221:]=u[220];g=u.sum(2)
# single dots and streaks of the videos' overlays: a pixel far from its surroundings that is not part of a drawn mark
med=nd.median_filter(u,(5,5,1));bad=(np.abs(u-med).sum(2)>34)&((u[...,2]-u[...,0])>24+g*.18);u[nd.binary_dilation(bad)]=med[nd.binary_dilation(bad)]
np.save('mm/bgf.npy',u.astype(np.float32));Image.fromarray(np.clip(np.concatenate([u,u],1)[:,:768]*3,0,255).astype(np.uint8)).resize((1920,600),0).save('mm/bg.png')
