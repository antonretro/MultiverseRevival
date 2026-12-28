"""mabrk.py: Mirrored Mansion's broken wing, finished -> art/brk_.png"""
import numpy as np
from PIL import Image
from scipy import ndimage as nd
import mafix as F
D=F.D;c=F.c;z=np.load(D+'brk_parts.npz');a=z['a'].copy();H,W=a.shape[:2];Y,X=np.mgrid[:H,:W];R,G,B=(a[...,i].astype(int) for i in range(3));mx=a[...,:3].max(2)
green=(G>R+25)&(G>B+25);dark=mx<70;grey=(np.abs(R-B)<60)&(B>=R-8)&(mx>48)&~green
lb,n=nd.label(grey,np.ones((3,3)));s=nd.sum(grey,lb,range(1,n+1));sky=np.isin(lb,1+np.nonzero(s>40)[0])
sea=(np.abs(a[...,:3].astype(int)-[201,106,86]).max(2)<22)&(Y>=196)&(((X>=416)&(X<736))|((X>=864)&(X<1136)));door=(X>=672)&(X<705)&(Y>=190)&(Y<225);sky|=sea&~door
sky|=(Y>=194)&(Y<204)&~dark&(R>150)&(G>100)&(((X>=416)&(X<736))|((X>=864)&(X<1136)))&~door
C=[(472,80),(672,80),(568,160),(928,80),(1008,160),(1088,112),(1312,112)]
for x,y in C:sky[np.abs(X-x)+np.abs(Y-y)<34]=False
junk=np.zeros((H,W),bool)
for x0,y0,x1,y1 in((255,125,290,146),(350,108,386,128),(410,85,450,130),(558,70,600,112),(858,30,906,64),(935,96,976,130),(955,0,1085,80),(1015,113,1055,140),(960,60,1010,90),(1090,40,1160,75),(1260,40,1300,70),(1295,175,1315,196),(1385,120,1430,140),(1578,122,1622,146),(36,148,76,162),(700,0,760,14),(805,60,870,82),(705,72,740,90)):junk[y0:y1,x0:x1]=True
wood=z['wood']&(mx<205)&(R>G*1.7);wood=nd.binary_opening(wood,np.ones((3,3)));wd=nd.binary_dilation(wood,np.ones((3,3)));brick=(R<100)&(R>G)&(mx>38)
doors=np.zeros((H,W),bool)
for x,y in((495,31),(671,17),(1081,32),(1377,112)):doors|=np.abs(X-x)+np.abs(Y-y)<44
j=junk&~wd&~doors&~green&~sky
k=j&~(mx<34)&~brick                                                                  # leftovers of coins and ghosts: sky or black, whichever is around them
clean_sky=(sky&~junk).astype(float);clean_dark=((mx<34)&~junk).astype(float);sk=sky|(junk&grey&~doors&~wd);A_=nd.uniform_filter(sk.astype(float),13);B_=nd.uniform_filter(((mx<34)|brick).astype(float)*~sk,13)
sky|=k&(A_>=B_);b=k&(A_<B_);a[b]=[0,0,0,255];small=j&~sky&(A_>.62);sky|=small
a[sky]=0
w=F.I['h1'][176-32:176+32,688-32:688+32].copy();m=w[...,:3].min(2)>170
for x,y in C:
    b=a[y-32:y+32,x-32:x+32];q=b[...,3]>0;old=(b[...,:3].min(2)>110);b[old]=[0,0,0,255];b[m]=[255,255,255,255]
o=a.copy();cp=lambda x,y,sx,sy,sx1,sy1,src=o:a.__setitem__((slice(y*16,(y+sy1-sy+1)*16),slice(x*16,(x+sx1-sx+1)*16)),src[c(sx,sy,sx1,sy1)].copy())
for x in range(94,100):o[c(x,13)]=o[c(88+x%3,13)];o[c(x,14)]=o[c(88+x%3,14)]
o[c(84,13,84,14)]=o[c(82,13,82,14)];o[c(85,13,85,14)]=o[c(91,13,91,14)];a[:]=o
def step(x0,top,sx0,stop):                                                           # six columns of ground, as on the right side
    for i in range(6):
        for y in range(top,15):a[c(x0+i,y)]=o[c(sx0+i,min(14,y-top+stop) if y-top<2 else 13+(y%2))]
step(2,12,85,12);step(8,11,91,11);step(14,10,97,10);step(20,9,97,10)
for y in range(0,15):
    if y<9 or y>11:a[c(0,y,1,y)]=F.I['h2'][c(0,6+y%2,1,6+y%2)]
    else:a[c(0,y,1,y)]=0
h=F.I['h1'];a[:,103*16:]=0;a[...,3][:,103*16:]=255
S=[22,23,24,21,22,23,24,25]+list(range(26,34))+[34,35,36,37,38,35,36,37]
for i,sx in enumerate(S):a[:,(103+i)*16:(104+i)*16]=h[16*16:31*16,sx*16:sx*16+16]
for x in(105,107,108,119,120,121,122,123,124,125,126):
    for y in(5,):a[c(x,y)]=F.W
a[c(105,5)]=h[c(23,21)];a[c(108,5)]=h[c(36,21)];a[c(121,5)]=F.I['hall'][c(30,5)];a[c(124,5)]=F.I['hall'][c(30,5)]
for x in range(103,127):
    if x<111 or x>118:
        for y in(4,6):a[c(x,y)]=F.W
for y in(4,5,6):a[c(103,y)]=F.O['h1d'][c(35,3)]
def specks(x0,x1):
    q=a[:,x0:x1];al=q[...,3]>0;l,n=nd.label(al,np.ones((3,3)));z=np.bincount(l.ravel());q[al&(z[l]<130)]=0
    rgb=q[...,:3].max(2);lit=(q[...,3]>0)&(rgb>60);red=lit&(q[...,0]>120)&(q[...,1]<110);l,n=nd.label(lit,np.ones((3,3)));z=np.bincount(l.ravel());d=nd.find_objects(l)
    for i,o in enumerate(d,1):
        h,w=o[0].stop-o[0].start,o[1].stop-o[1].start
        if z[i]<120 and 5<h<20 and w<20:
            m=l==i;r=nd.binary_dilation(m,np.ones((3,3)),iterations=2)&~m
            if (rgb[r]<40).mean()>.8 and (q[...,0][m].mean()>110 or q[...,2][m].mean()>90):q[m]=[0,0,0,255]
for x0,x1 in((32,1648),):specks(x0,x1)
for x,y,x1,y1 in((54.5,2.5,57,4),(59,6,61.5,8.3)):                                    # what is left of two coins on black
    a[int(y*16):int(y1*16),int(x*16):int(x1*16)][a[int(y*16):int(y1*16),int(x*16):int(x1*16),0]>90]=[0,0,0,255]
near=np.zeros((H,W),bool)
for x,y in C:near|=np.abs(X-x)+np.abs(Y-y)<36
for x,y in((1081,32),(671,17)):near|=np.abs(X-x)+np.abs(Y-y)<35
def band(x0,y0,x1,y1):                                                                # a ghost's smear: along a tilted wall everything is the same, so look further down the slope
    b=(X>=x0*16)&(X<x1*16)&(Y>=y0*16)&(Y<y1*16)&~near;yy,xx=np.nonzero(b);sky=np.zeros(len(yy))
    for k in(70,78,86,94,102):sky+=o2[np.clip(yy+k,0,H-1),np.clip(xx+k,0,W-1),3]==0
    a[yy,xx]=np.where((sky>2)[:,None],[0,0,0,0],[0,0,0,255])
o2=a.copy();band(63.6,0,67.4,6);band(39.6,0,41.6,1.7)
for x0,y0,x1,y1 in((54,2.2,57.3,4.3),(58.8,5.6,62,8.5)):
    b=(X>=x0*16)&(X<x1*16)&(Y>=y0*16)&(Y<y1*16)&~near&(a[...,3]>0)&(a[...,:3].max(2)<125)&(a[...,:3].max(2)>8);a[b]=[0,0,0,255]
q=a[0:76,495-45:495+45].copy();m=(np.abs(np.mgrid[:76,:90][1]-45)+np.abs(np.mgrid[:76,:90][0]-31))<41;t=a[1:77,1081-45:1081+45];t[m]=q[m]
from scipy import ndimage as nd
for x0,y0,x1,y1 in((886,112,918,146),(974,200,1006,234)):                                  # two ghosts left in the big window: everything loose on the sky side of the slanted wall
    b=(X>=x0)&(X<x1)&(Y>=y0)&(Y<y1)&(X-800-Y<-8)&~((a[...,0]>100)&(a[...,1]<80)&(a[...,2]<60));a[b]=0;l,n=nd.label((a[...,3]>0)&(X>=x0)&(X<x1)&(Y>=y0)&(Y<y1)&(X-800-Y<-8));z=np.bincount(l.ravel())
    for q in range(1,n+1):
        if z[q]<60:a[l==q]=0
b=(X>=992)&(X<1026)&(Y>=82)&(Y<100)&(a[...,3]>0)&(a[...,1]>60)&(a[...,1].astype(int)>=a[...,0].astype(int)-34);a[b]=0
b=(X>=800+130+(Y*.957).astype(int)+2)&(X<982)&(Y<34)&(a[...,3]==0);a[b]=[0,0,0,255]          # the tilted window's ragged edge
for x0,y0,x1,y1 in((1056,46,1080,68),):b=(X>=x0)&(X<x1)&(Y>=y0)&(Y<y1)&(a[...,:3].min(2)>90);a[b]=[0,0,0,255]
F.I['brk']=a;Image.fromarray(a).save(D+'art/brk_.png');F.look('brk')
