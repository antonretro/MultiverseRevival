"""udfix.py: Until Death Do Us Part, last repairs after udart.py -> yt/ud/art/<room>_.png with a see-through sky, grave.png (the heart grave), looks w_<room>.png (red = solid).
Rows of room n are the video's plus 4."""
import sys;sys.path.insert(0,'C:/mvr_video/work/kit')
import numpy as np
from PIL import Image,ImageDraw
from scipy import ndimage as nd
from kb import heal,rects
D='C:/mvr_video/yt/ud/';I={n:np.asarray(Image.open(D+f'art/{n}.png').convert('RGB')).astype(np.float32).copy() for n in 'mn'};R0={n:a.copy() for n,a in I.items()}
c=lambda x,y,x1=None,y1=None:(slice(y*16,((y if y1 is None else y1)+1)*16),slice(x*16,((x if x1 is None else x1)+1)*16))
def cp(n,x,y,m,sx,sy,sx1=None,sy1=None):
    a=I[m][c(sx,sy,sx1,sy1)].copy();d=I[n][y*16:y*16+a.shape[0],x*16:x*16+a.shape[1]];d[...]=a[:d.shape[0],:d.shape[1]]
def black(n,*L):
    for x,y in rects(*L):I[n][c(x,y)]=0
ROCK=lambda n,*L:[cp(n,x,y,'m',x%2,28+y%2) for x,y in rects(*L)]
# the heart grave, cut from the lowest room
g=I['m'][c(12,53,13,54)].copy();b=g.max(2)<30;l,k=nd.label(b);edge=set(l[0])|set(l[:,0])|set(l[:,-1]);al=np.where(np.isin(l,[i for i in edge if i]),0,255);l,k=nd.label(al>0);z=np.bincount(l.ravel());z[0]=0;al[l!=z.argmax()]=0
Image.fromarray(np.dstack([g,al]).astype(np.uint8)).save(D+'art/grave.png')
# --- room m: sky first (graveyard), then things
m=I['m'];sky=np.zeros(m.shape[:2],bool);s0=np.median(m[60:100,100:300].reshape(-1,3),0);print('sky',s0)
near=np.abs(m-s0).max(2)<9;l,k=nd.label(near[:14*16]);keep=np.bincount(l.ravel());sky[:14*16]=np.isin(l,[i for i in np.unique(l) if i and keep[i]>12])
H=np.zeros_like(sky);H[:26,:]=1;H[:56,:66]=1;H[16:104,:330]=1                             # score, title: all that is sky; stars stay
star=(m.min(2)>110)&~sky;l,k=nd.label(star,np.ones((3,3)));n=np.bincount(l.ravel());star=star&(n[l]<14)
sky|=H&~star;sky[60:80,370:396]=1                                                          # the talk bubble
sky[70:80,340:350]=1;SKY_M=sky
black('m',(3,18,3,18),(4,35,8,35),(4,39,8,39),(5,33,6,33),(7,16,7,16),(3,31,3,31),(12,47,12,47),(17,47,17,47),(12,51,13,52),(18,51,20,53),(5,23,5,23),(5,58,5,59));cells=[(12,53),(13,53),(12,54),(13,54)];black('m',(12,53,13,54))
cp('m',3,50,'m',2,53,4,54);ROCK('m',(0,14,3,16));cp('m',4,14,'m',5,15);cp('m',4,15,'m',5,15);cp('m',4,16,'m',5,15);sky[2*16:3*16+6,:4*16]=1;black('m',(23,8,25,8))
heal(m,[(3,51),(4,51),(3,50),(3,52)],[(4,35)])
# --- room n
n=I['n'];Y=4
s1=np.median(n[80:120,100:300].reshape(-1,3),0);print('sky 2',s1);z=np.zeros(n.shape[:2],bool);q=np.abs(n-s1).max(2)<14;l,k=nd.label(q[:18*16,:26*16]);t=np.bincount(l.ravel());z[:18*16,:26*16]=np.isin(l,[i for i in np.unique(l) if i and t[i]>9])
z[:10*16,2*16:24*16]|=~((n[:10*16,2*16:24*16].min(2)>90));z[:7*16+0,:26*16]|=~(n[:7*16,:26*16].min(2)>90);z[7*16:11*16,3*16-8:4*16]|=n[7*16:11*16,3*16-8:4*16].min(2)>90 ;z[c(12,12,13,13)]=1;SKY_N=z
star=(n.min(2)>110)&~z;star[:,26*16:]=0;star[18*16:]=0;z[c(3,8)]=1;z[c(3,10)]=1;z[13*16+10:14*16+4,12*16:14*16]=1;z[:11*16,:2*16]|=~star[:11*16,:2*16]
for x,y in((3,17),(29,17),(55,17),(29,32),(55,32),(81,32),(3,47),(29,47),(55,47),(81,47)):black('n',(x,y+Y,x,y+Y))
black('n',(2,14+Y,4,19+Y),(2,20+Y,11,22+Y),(2,23+Y,4,25+Y),(2,28+Y,4,29+Y),(3,30+Y,3,37+Y),(2,41+Y,4,48+Y),(2,50+Y,11,54+Y),(12,26+Y,13,27+Y),(88,40+Y,94,40+Y),(90,41+Y,91,44+Y),(65,49+Y,66,51+Y),(64,52+Y,66,52+Y),(90,54+Y,91,57+Y),(64,49+Y,66,51+Y),(86,39+Y,94,40+Y),(73,22,73,27),(66,38,67,40))
ROCK('n',(3,59,3,59)) if False else None
cp('n',2,30+Y,'n',2,30+Y)
ROCK('n',(0,20+Y,1,24+Y),(0,50+Y,1,53+Y));cp('n',26,32+Y,'n',20,33+Y,21,33+Y) if False else None
C=[(26,22),(27,22),(29,23),(30,23),(38,25),(39,25),(42,21),(43,21),(44,21),(64,24),(65,24),(63,36),(64,36),(69,38),(70,38),(34,50),(35,50),(38,50),(39,50),(60,54),(61,54),(65,27-1),(11,22),(12,22),(12,21),(26,32),(27,32)]
heal(n,[(x,y+Y) for x,y in C],[(x,y+Y) for x,y in((28,22),(41,21),(45,21))])
# never seen: solid rock
ROCK('n',(26,0,103,14+Y),(78,0,103,29+Y),(97,30+Y,103,30+Y),(98,30+Y,103,31+Y),(76,15+Y,77,16+Y));n[(np.arange(n.shape[0])<(14+Y)*16)[:,None].repeat(n.shape[1],1)&(np.arange(n.shape[1])<26*16)[None].repeat(n.shape[0],0)&(n.max(2)<1)&~z]=0
THINGS=dict(m=rects((10,8,16,9),(3,12,5,12),(19,5,24,6),(12,15,13,16),(20,22,25,22),(7,25,9,25),(14,25,17,25),(3,44,8,47),(9,47,11,47),(14,46,16,47),(17,47,22,47),(8,53,11,54),(5,60,20,61),(17,36,22,41),(12,26,13,28),(3,17,4,18),(6,10,7,11),(6,10,6,12)),
  n=rects((2,8+Y,23,12+Y),(4,15+Y,4,17+Y),(12,17+Y,13,18+Y),(22,20+Y,23,20+Y),(42,24+Y,44,24+Y),(34,25+Y,35,26+Y),(8,25+Y,8,26+Y),(17,25+Y,17,26+Y),(50,24+Y,51,25+Y),(54,26+Y,56,27+Y),(62,27+Y,67,27+Y),(59,32+Y,61,32+Y),(68,32+Y,70,32+Y),(59,36+Y,61,36+Y),(68,36+Y,70,36+Y),(41,38+Y,44,38+Y),(48,34+Y,49,34+Y),(50,43+Y,73,43+Y),(59,58+Y,75,58+Y),(28,24+Y,29,24+Y),(36,27+Y,38,27+Y),(14,27+Y,15,27+Y),(5,37+Y,6,37+Y),(73,25+Y,74,25+Y),(62,26+Y,63,26+Y)))
SEMI=dict(m=rects((7,20,8,20),(5,26,6,26),(3,34,8,34),(7,38,8,38),(3,42,4,42),(17,42,18,42),(6,56,7,56),(18,56,19,56)),
  n=rects((2,17,6,17),(3,42,4,42),(45,41,46,41),(48,41,49,41),(28,56,35,56),(45,56,49,56),(54,56,55,56),(74,56,75,56),(22,59,23,59)))
SPIKE=dict(m=set(),n=rects((42,28,44,28),(62,31,67,31),(59,36,61,36),(68,36,70,36),(50,47,53,47),(57,47,72,47),(59,62,75,62),(59,40,61,40),(68,40,70,40),(41,42,44,42)))
ORANGE=dict(m=rects((23,7,25,7),(12,55,13,55)),n=rects((2,29,4,29),(90,47,91,47),(64,56,66,56),(90,61,91,61),(3,59,3,59)))
NOT=dict(m=rects((0,0,25,12))-rects((5,13,25,13),(7,12,25,12),(8,11,25,11),(9,10,25,10),(17,9,25,9),(18,8,25,8),(19,7,25,7))|rects((23,8,25,8)),
  n=rects((2,30,4,31),(7,36,9,41),(10,36,11,42),(12,39,17,43),(16,44,17,44),(18,40,19,45),(4,34,4,34),(20,40,23,46),(28,43,30,46),(31,40,35,45),(36,43,49,46),(34,57,35,57),(42,57,43,57),(63,58,64,58),(86,57,86,57),(95,57,95,57),(5,58,24,61),(28,57,49,61),(2,8,25,16),(50,57,53,58) ,(56,57,57,59),(76,53,83,55),(97,53,101,55),(86,60,89,61),(92,60,96,61),(59,60,75,61),(80,43,101,46),(77,30,75,29),(55,45,74,46),(50,40,53,40),(57,30,58,30),(54,28,56,30),(72,28,76,28),(5,30,10,30),(32,28,35,31),(14,30,18,31),(36,28,41,31),(46,28,53,29))-rects((5,57,5,61),(24,9,25,61),(0,9,1,63),(24,43,27,46),(32,29,32,31),(35,31,35,31),(50,57,53,58),(28,28,31,31)))
def solid(n):
    """rock and bright brick = solid; bones (white), graves, arrows and the brick heaps in the background are not"""
    a=I[n];h,w=a.shape[0]//16,a.shape[1]//16;q=a.reshape(h,16,w,16,3);v=q.mean((1,3,4));white=(q.min(4)>195).sum((1,3))
    al=dict(m=SKY_M,n=SKY_N)[n].reshape(h,16,w,16).mean((1,3))
    return ({(x,y) for y in range(h) for x in range(w) if v[y,x]>38 and white[y,x]<9 and al[y,x]<.5 and (x,y) not in THINGS[n] and (x,y) not in NOT[n]}-SEMI[n]-SPIKE[n])|ORANGE[n]|({(5,30)} if n=='n' else set())        # the side of the shaft under the fourth grave
def look(n,al,z=2):
    a=I[n];H,W=a.shape[:2];p=Image.fromarray(np.where(al[...,None],[70,0,70],a).round().clip(0,255).astype(np.uint8)).resize((W*z,H*z),0).convert('RGBA');o=Image.new('RGBA',p.size);d=ImageDraw.Draw(o)
    for x,y in solid(n):d.rectangle((x*16*z+3,y*16*z+3,x*16*z+16*z-4,y*16*z+16*z-4),outline=(255,40,40,255))
    for S,k in((SEMI[n],(255,255,0,255)),(SPIKE[n],(0,255,255,255)),(ORANGE[n],(255,160,0,255))):[d.rectangle((x*16*z+6,y*16*z+6,x*16*z+16*z-7,y*16*z+16*z-7),outline=k) for x,y in S]
    for x in range(0,W//16,5):d.line((x*16*z,0,x*16*z,H*z),fill=(0,120,255,255));[d.text((x*16*z+2,q*32+1),str(x),fill=(0,255,0,255)) for q in range(0,64,15)]
    for y in range(0,H//16,5):d.line((0,y*16*z,W*z,y*16*z),fill=(0,120,255,255));[d.text((q*32+2,y*32+11),str(y),fill=(0,255,0,255)) for q in range(0,W//16,25)]
    Image.alpha_composite(p,o).convert('RGB').save(D+f'w_{n}.png')
if __name__=='__main__':
    for n_,al in(('m',SKY_M),('n',SKY_N)):Image.fromarray(np.dstack([I[n_].round().clip(0,255),np.where(al,0,255)]).astype(np.uint8)).save(D+f'art/{n_}_.png');look(n_,al)
