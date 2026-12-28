"""gicells.py: Gravity Insanity's maps cut into 16 px cells and sorted: cells that agree on most pixels are one kind (coins, creatures and ropes in front don't matter)
-> yt/gi/cells.npz: per map a grid of kinds; K = the clean picture of each kind (median of its best copies); a sheet of them"""
import numpy as np
from PIL import Image,ImageDraw
Y='C:/mvr_video/yt/gi/';N=('M1','M2','M3','M4','M5','M6','B1');OX=2;A=[];W=[];V=[]
for n in N:
    m=np.load(Y+n+'.npz')['m'];h,w=m.shape[0]//16,(m.shape[1]-OX)//16
    for y in range(h):
        for x in range(w):
            c=m[y*16:y*16+16,OX+x*16:OX+x*16+16];ok=c[...,3]>0
            if ok.mean()>.8:A.append(c[...,:3]);W.append((n,x,y));V.append(ok)
A=np.array(A).astype(np.int16);V=np.array(V);F=A.reshape(len(A),-1,3);lab=-np.ones(len(A),int);K=[]
left=np.arange(len(A))
while len(left) and len(K)<400:
    s=F[left][:,::5].sum(2);best=None                         # the seed with the most near copies among a few
    for i in np.random.default_rng(len(K)).choice(left,min(14,len(left)),False):
        d=np.abs(F[left]-F[i]).max(2);g=(d<26).mean(1)>.62
        if best is None or g.sum()>best[0]:best=(int(g.sum()),i,g)
    g=best[2];ref=np.median(F[left[g]],0)
    d=np.abs(F[left]-ref).max(2);q=(d<26).mean(1);g=q>.6
    if not g.any():g=left==best[1];q=g*1.
    o=left[g][np.argsort(-q[g])][:40];K.append(np.median(F[o],0).reshape(16,16,3));lab[left[g]]=len(K)-1;left=left[~g]
print(len(A),'cells',len(K),'kinds');n=np.bincount(lab,minlength=len(K));O=np.argsort(-n);R=np.empty(len(K),int);R[O]=np.arange(len(K));K=np.array(K)[O];lab=np.where(lab>=0,R[lab],-1);n=n[O]
G={}
for k,(m,x,y) in enumerate(W):G.setdefault(m,{})[x,y]=lab[k]
out={}
for m,g in G.items():
    a=-np.ones((max(y for x,y in g)+1,26),int)
    for (x,y),v in g.items():a[y,x]=v
    out['g_'+m]=a
np.savez(Y+'cells.npz',K=K,n=n,**out);print(n[:120])
im=Image.new('RGB',(20*66,8*78),(255,0,255));d=ImageDraw.Draw(im)
for k in range(min(160,len(K))):im.paste(Image.fromarray(K[k].astype(np.uint8)).resize((64,64),0),(k%20*66,k//20*78));d.text((k%20*66+1,k//20*78+64),f'{k}:{n[k]}',fill=(255,255,255))
im.save(Y+'kinds.png')
