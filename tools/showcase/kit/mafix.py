"""mafix.py: Mirrored Mansion's rooms, last repairs after maart.py -> yt/ma/art/<room>_.png with a see-through sky, looks in yt/ma/w_<room>.png"""
import numpy as np
from PIL import Image,ImageDraw
from scipy import ndimage as nd
from scipy.cluster.vq import kmeans2
D='C:/mvr_video/yt/ma/'
I={n:np.dstack([np.asarray(Image.open(D+f'art/{n}.png')),np.full(np.asarray(Image.open(D+f'art/{n}.png')).shape[:2],255,np.uint8)]) for n in('h1','h1d','h2','h2d','hall','thw','brk','out','goal')}
O={n:a.copy() for n,a in I.items()};c=lambda x,y,x1=None,y1=None:(slice(y*16,((y if y1 is None else y1)+1)*16),slice(x*16,((x if x1 is None else x1)+1)*16))
def cp(n,x,y,m,sx,sy,sx1=None,sy1=None,src=O):
    a=src[m][c(sx,sy,sx1,sy1)];d=I[n][y*16:y*16+a.shape[0],x*16:x*16+a.shape[1]];d[...]=a[:d.shape[0],:d.shape[1]]
u,k=np.unique(np.stack([O['h1'][c(x,y)].ravel() for y in range(31) for x in range(73) if O['h1'][c(x,y)].mean()>150]),axis=0,return_counts=True);W=u[k.argmax()].reshape(16,16,4);B=np.zeros((16,16,4),np.uint8);B[...,3]=255
def wall(n,*C):
    for q in C:
        x0,y0,x1,y1=q if len(q)==4 else (*q,*q)
        for y in range(y0,y1+1):
            for x in range(x0,x1+1):I[n][c(x,y)]=W
def black(n,*C):
    for q in C:
        x0,y0,x1,y1=q if len(q)==4 else (*q,*q)
        for y in range(y0,y1+1):
            for x in range(x0,x1+1):I[n][c(x,y)]=B
def smooth(n):                                                                      # wallpaper with a stray line or speck
    for y in range(I[n].shape[0]//16):
        for x in range(I[n].shape[1]//16):
            a=I[n][c(x,y)]
            q=np.abs(a.astype(int)-W).max(2)>12;r=q.any(1)
            if 0<(np.abs(a.astype(int)-W).max(2)>40).mean()<.075 or (r.any() and r.sum()<=2 and (r[0] or r[15] or r[:2].any() or r[14:].any())) or ((q>0).any() and (q>0).mean()<.45 and (a[...,0].astype(int)-a[...,2]).max()<160 and (a[...,:3].max(2)<130).any(1).sum()<=1):a[...]=W
def raw(n,m,dy,*C):                                                                 # the portraits: straight from the video, eight colours each
    A=np.asarray(Image.open(D+f'map/{m}.png').convert('RGB')).astype(float)[dy:]
    for x,y in C:
        t=A[c(x,y)].reshape(-1,3);G,l=kmeans2(t,8,seed=2,minit='++');G[G.min(1)>225]=255;G[G.max(1)<30]=0;I[n][c(x,y)][...,:3]=G[l].round().clip(0,255).reshape(16,16,3)
P1=((2,24),(6,26),(7,22),(9,24),(12,26),(11,22),(23,21),(36,21));raw('h1','h1',0,*P1)
CEIL=O['h2'][c(33,1,36,1)].copy()
def ceiling(n,x0,x1):
    for x in range(x0,x1+1):I[n][c(x,0)]=CEIL[:,x%4*16:x%4*16+16]
# --- first house, bright
wall('h1',(16,25),(17,25),(29,25),(30,25));cp('h1',55,20,'h1d',55,20,57,20)
# --- first house, dark
for x,y in P1:cp('h1d',x,y,'h1',x,y,src=I)
wall('h1d',(7,10,8,15));cp('h1d',59,17,'h1',59,17,61,18);cp('h1d',57,24,'h1',57,24,59,25);cp('h1d',60,1,'h1',60,1,62,1)
for x in(16,29,42):cp('h1d',x,22,'h1',x,22,x+1,23)
cp('h1d',63,0,'h1',63,0,63,3);cp('h1d',63,26,'h1',63,26,63,28)
for y in(1,2):cp('h1d',5,y,'h1d',5,3+(y+1)%2,6,3+(y+1)%2)
# --- second house
for x,y in((0,1),(0,2),(0,3),(1,1),(1,2),(1,3)):cp('h2',x,y,'h2',x,6+y%2)
cp('h2',2,0,'h2',8,0,12,1);wall('h2',(2,2,3,3));black('h2',(3,9,4,9),(3,12,4,12),(3,15,4,15),(28,4),(51,4),(60,4),(83,4),(66,13),(29,27,30,27),(33,27,34,27))
for x in(39,47,63,69,73,79):cp('h2',x,6,'h2',31,6,32,6)
cp('h2',71,2,'h2',35,2,37,5);cp('h2',37,2,'h2',34,2,36,3);black('h2',(55,16),(56,16),(55,24),(56,24))
for x in(54,55,56,57):cp('h2',x,2,'h2',54,5);cp('h2',x,3,'h2',54,5);cp('h2',x,1,'h2',56,1)
cp('h2',36,27,'h2d',36,27,109,30);cp('h2',28,28,'h2d',28,28,35,30);PZ=((12,21),(25,21),(78,26),(81,26),(86,26),(89,26),(94,26),(97,26));raw('h2','h2',0,*PZ)
T=I['h2'].copy();b=O['h2d'];I['h2d'][:16*13]=T[:16*13];I['h2d'][13*16:16*16,:28*16]=T[13*16:16*16,:28*16]
for x,y in PZ:I['h2d'][c(x,y)]=T[c(x,y)]
cp('h2d',2,15,'h2',2,15,6,15,src=I);wall('h2d',(2,20,4,20),(86,27),(87,27),(88,27),(90,27),(91,27),(94,27),(95,27),(96,27),(83,27),(102,26,104,27),(101,27));black('h2d',(63,27,64,27),(66,13),(55,24,56,24),(55,16,56,16))
for q in((105,21,107,21),):cp('h2',*q[:2],'h2',*q);
# --- the hall: its dark left end from the lit part
cp('hall',2,0,'hall',24,0,31,1);cp('hall',10,0,'hall',24,0,31,1)
for x in range(0,30):cp('hall',x,8,'hall',49+x%12,8,None,9)
for x in range(0,22):cp('hall',x,10,'hall',49+x,10,None,14) if 49+x<71 else 0
for y in range(0,9):cp('hall',0,y,'h2',0,6+y%2,1,6+y%2)
wall('hall',(2,2,69,7))
for x in(16+2,36-1,52,64):pass
for x in(6,18,35,52,64):cp('hall',x,4,'hall',18,4,19,5)
for x in(3,10,15,22,33,38,49,56,61,68):cp('hall',x-1,2,'hall',21,2,23,3);cp('hall',x,6,'hall',22,6,22,7)
for x in(5,8,17,20,51,54,63,66):cp('hall',x,7,'hall',20,7)
cp('hall',58,6,'hall',58,6,59,7);raw('hall','hall',4,(25,5),(30,5),(41,5),(46,5));cp('hall',62,0,'hall',50,0,57,1)
for y in range(4,8):I['hall'][c(70,y)]=O['h1d'][c(35,3)];I['hall'][c(71,y)]=W
black('hall',(88,11,88,12),(93,11,93,12),(89,5,90,5),(84,8,85,8),(94,5),(87,11,87,12),(89,11),(92,11,92,12),(94,11));cp('hall',42,10,'hall',45,10,45,12)
# --- the Thwomp's room
for y in range(0,4):cp('thw',0,y,'thw',0,4+y%2,1,4+y%2);cp('thw',24,y,'thw',24,4+y%2,25,4+y%2)
for x in(*range(0,11),*range(15,26)):cp('thw',x,0,'thw',7+x%4,0,None,1)
black('thw',(0,11,2,12),(12,7),(13,7)) if False else black('thw',(0,11,2,12))
# leftovers seen in the game
clean=O['hall'][c(24,0,31,1)].copy()
for x in range(2,70):I['hall'][c(x,0,x,1)]=clean[:,(x-24)%8*16:(x-24)%8*16+16]
for x in(3,10,15,22,33,38,49,56,61,68):I['hall'][c(x-1,2,x-1,3)][:,:10]=np.concatenate([W,W])[:,:10]
for x in range(70,77):
    for y in range(0,3):I['hall'][c(x,y)]=O['hall'][c(78+x%6,y)]
    I['hall'][c(x,3)]=O['hall'][c(78+x%4,3)]
for x in(70,71):
    for y in(2,3):I['hall'][c(x,y)]=O['hall'][c(78+x%4,3)] if y==3 else B
wall('h2',(4,2),(5,2),(9,2),(10,2),(87,27),(88,27),(95,27),(96,27));wall('h2d',(4,2),(5,2),(9,2),(10,2),(101,26),(100,26));cp('h2',58,19,'h2d',58,19,59,19);black('h2',(63,27,64,27),(66,13));black('h2d',(66,13));cp('h1d',58,26,'h1',58,26,59,26)
for n in('h1','h1d','h2','h2d','hall'):smooth(n)
for y in(1,2):cp('h1',36,y,'h1',38,4,39,4);cp('h1',35,1,'h1',35,3);cp('h1',37,1,'h1',42,1,43,2);cp('h1',34,1,'h1',36,4,None,6)
ceiling('h1',34,63);ceiling('h1d',5,63)
def look(n,z=2):
    a=I[n];H,Q=a.shape[:2];p=Image.new('RGBA',(Q,H),(255,0,255,255));q=Image.fromarray(a);p.paste(q,(0,0),q);p=p.convert('RGB').resize((Q*z,H*z),0);d=ImageDraw.Draw(p)
    for x in range(0,Q//16,5):d.line((x*16*z,0,x*16*z,H*z),fill=(0,120,255));d.text((x*16*z+2,1),str(x),fill=(0,255,0))
    for y in range(0,H//16,5):d.line((0,y*16*z,Q*z,y*16*z),fill=(0,120,255));d.text((2,y*16*z+1),str(y),fill=(0,255,0))
    p.save(D+f'w_{n}.png')
if __name__=='__main__':
    for n in I:Image.fromarray(I[n]).save(D+f'art/{n}_.png');look(n)
