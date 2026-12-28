"""masky.py: the three open-air rooms of Mirrored Mansion (outside, broken wing, roof) with the sky cut out -> art/out_.png, brk_.png, goal_.png"""
import numpy as np
from PIL import Image
from scipy import ndimage as nd
from scipy.cluster.vq import kmeans2
import mafix as F
D=F.D;c=F.c
def raw(n,k,seen=1):
    a=np.asarray(Image.open(D+f'map/{n}.png').convert('RGB')).astype(float)[:240];q=a.reshape(-1,3);r=np.random.default_rng(2);G,_=kmeans2(q[r.choice(len(q),40000)],k,seed=2,minit='++');G[G.min(1)>240]=255;G[G.max(1)<34]=0;o=np.zeros_like(q)
    for i in range(0,len(q),40000):o[i:i+40000]=G[((q[i:i+40000,None]-G[None])**2).sum(2).argmin(1)]
    return np.dstack([o.reshape(a.shape),np.full(a.shape[:2],255)]).round().clip(0,255).astype(np.uint8)
def outline(core,dark):                                                              # a thing and the dark line around it
    return core|(nd.binary_dilation(core,np.ones((3,3)),iterations=1)&dark)
Y,X=np.mgrid[:240,:416]
# --- outside
a=raw('out',30);R,G,B=(a[...,i].astype(int) for i in range(3));dark=a[...,:3].max(2)<75;top=np.select([X<144,X<240],[208,192],176);keep=Y>=top;pit=(X>=288)&(X<336);keep&=~(pit&(Y>=184))
near=(Y<top)&(Y>=top-34)&(X<350);green=(G>R+25)&(G>B+25)&near;keep|=outline(green,dark&near)
b=(X>=50)&(X<94)&(Y>=193)&(Y<208);keep|=b&((R>190)&(G>95)|dark);f=pit&(Y>=166)&(Y<184);keep|=f&((a[...,:3].min(2)>200)|dark|(R>200)&(G>140))
house=(X>=352)|((X>=320)&(Y<98))|((X>=336)&(Y<104));keep|=house
for x in range(20,26):a[:48,x*16:x*16+16]=np.concatenate([a[112:128,x*16:x*16+16] if x in(22,) else a[80:96,x*16:x*16+16]]*3)
a[32:48,368:400]=np.asarray(raw('out',30))[64:48:-1,368:400] if False else a[32:48,368:400];a[~keep]=0;F.I['out']=a
# --- the roof with the goal
a=raw('goal',30);R,G,B=(a[...,i].astype(int) for i in range(3));dark=a[...,:3].max(2)<60;inside=((np.abs(X-191.5)<64)&(Y>np.abs(X-191.5)+2)&(Y<160))|((X<130)&(Y>=96)&(Y<160))|((X<128)&(Y>=167)&(Y<208))
steps=((X>=144)&(X<240)&(Y>=144)&(Y<160))|((X>=160)&(X<224)&(Y>=128)&(Y<160));orange=(R>200)&(G>90)&(G<190)&(B<110)&inside&~steps
lb,n=nd.label(nd.binary_dilation(orange,iterations=1));z=nd.sum(orange,lb,range(1,n+1));orange&=np.isin(lb,1+np.nonzero(z>60)[0]);keep=~inside|steps|outline(orange,dark)|outline((R>170)&(G>80)&(G<140)&(B>70)&(B<130)&(X>=172)&(X<212)&(Y>=126)&(Y<160),dark)
a[Y>=208]=np.where(((X<128)&(Y>=208))[Y>=208][:,None],[0,0,0,255],a[Y>=208]);a[c(2,2,5,3)]=[0,0,0,255];a[~keep]=0;F.I['goal']=a
# --- the broken wing
a=raw('brk',40);H,W=a.shape[:2];Y,X=np.mgrid[:H,:W];R,G,B=(a[...,i].astype(int) for i in range(3));wood=(R>B*1.7+20)&(R>G*1.35)&(R<215);dark=a[...,:3].max(2)<70
g=(np.abs(R-B)<60)&(B>=R-8)&(a[...,:3].max(2)>48);lb,n=nd.label(g,np.ones((3,3)));z=nd.sum(g,lb,range(1,n+1));sky=np.isin(lb,1+np.nonzero(z>420)[0])
out=dict(a=a,sky=sky,wood=wood,dark=dark);np.savez_compressed(D+'brk_parts.npz',**out)
v=a.copy();v[sky]=[255,0,255,255];Image.fromarray(v).resize((W*2,H*2),0).save(D+'w_brk.png')
for n in('out','goal'):Image.fromarray(F.I[n]).save(D+f'art/{n}_.png');F.look(n)
