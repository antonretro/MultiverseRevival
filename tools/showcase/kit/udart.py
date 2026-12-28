"""udart.py: "Until Death Do Us Part" (TheLBcats) as clean pixel art. Two rooms, both 64 rows tall: m = graveyard + first crypt, n = the big crypt.
Every 16x16 cell becomes the average of all cells that show the same tile, then a small palette -> yt/ud/art/<room>.png, look with cell numbers v_<room>.png"""
import numpy as np,os
from PIL import Image,ImageDraw
from scipy.cluster.vq import kmeans2
D='C:/mvr_video/yt/ud/'
rd=lambda n:(np.asarray(Image.open(D+f'map/{n}.png').convert('RGB')).astype(np.float32),np.load(D+f'map/{n}.npz')['n'].astype(int))
c1,k1=rd('c1');A=np.load(D+'a.npy',mmap_mode='r');F=np.stack([np.asarray(A[i]) for i in range(76,123) if abs(int(A[i][60,20:60].astype(int).sum(1).mean())-int(A[76][60,20:60].astype(int).sum(1).mean()))<60]);print('graveyard frames',len(F))
g=np.median(F,0).astype(np.float32);best=212                                # measured where he falls from one into the other
m=np.zeros((1024,416,3),np.float32);nm=np.zeros((1024,416),int);m[best:]=c1[:812];nm[best:]=k1[:812];m[:236]=g[:236];nm[:236]=len(F)
c2,k2=rd('c2');up=lambda a:np.concatenate([np.zeros((64,*a.shape[1:]),a.dtype),a[:960,:1664]]);M=dict(m=m,n=up(c2));N=dict(m=nm,n=up(k2))         # both rooms are 64 rows; the big one's top four never came into view
cut=lambda a:a.reshape(a.shape[0]//16,16,a.shape[1]//16,16,-1).transpose(0,2,1,3,4)
C={n:cut(M[n]) for n in M};K={n:cut(N[n][...,None])[...,0].min((2,3)) for n in M}
T=[];S=[]
for n in M:
    for y,x in zip(*np.nonzero(K[n]>=6)):
        if n=='m' and y<14 or n=='n' and y<17 and x<26:continue
        T.append(C[n][y,x].ravel());S.append((n,int(x),int(y)))
T=np.array(T);left=np.ones(len(T),bool);bank=[];cnt=[];small=T.reshape(-1,4,4,4,4,3).mean((2,4)).reshape(len(T),-1)
for i in np.argsort([-K[n][y,x] for n,x,y in S]):
    if not left[i]:continue
    k=np.nonzero(left&(np.abs(small-small[i]).max(1)<13))[0];d=np.abs(T[k]-T[i]);k=k[(np.percentile(d,97,axis=1)<30)&(d.mean(1)<7)];k=np.union1d(k,[i]);bank.append(np.median(T[k],0));cnt.append(len(k));left[k]=False
bank=np.array(bank);cnt=np.array(cnt);print('cells',len(T),'different',len(bank),'seen 3 times or more',int((cnt>2).sum()))
P=np.concatenate([b.reshape(-1,3) for b,c in zip(bank,cnt) for _ in range(min(c,4))]+[g.reshape(-1,3)[::3]]);r=np.random.default_rng(1);G,_=kmeans2(P[r.choice(len(P),60000)],30,seed=2,minit='++');G=np.concatenate([G,[[0,0,0],[255,255,255]]]);print(sorted(G.round().astype(int).tolist()))
def snap(a):
    q=a.reshape(-1,3);o=np.zeros_like(q)
    for i in range(0,len(q),40000):o[i:i+40000]=G[((q[i:i+40000,None]-G[None])**2).sum(2).argmin(1)]
    return o.reshape(a.shape)
bs=bank.reshape(-1,4,4,4,4,3).mean((2,4)).reshape(len(bank),-1);often=cnt>2
for n in M:
    out=np.zeros_like(M[n]);bad=[]
    for y in range(C[n].shape[0]):
        for x in range(C[n].shape[1]):
            t=C[n][y,x].ravel()
            if K[n][y,x]<1:continue
            s=t.reshape(4,4,4,4,3).mean((1,3)).ravel();e=np.abs(bs-s).sum(1)-(often*90);k=np.argsort(e)[:40];d=np.array([np.percentile(np.abs(bank[j]-t),94)+np.abs(bank[j]-t).mean()-min(18,7*np.log2(cnt[j])) for j in k]);j=k[d.argmin()]
            if d.min()<30:t=bank[j]
            else:bad.append((x,y))
            out[y*16:y*16+16,x*16:x*16+16]=t.reshape(16,16,3)
    out=snap(out).round().astype(np.uint8);Image.fromarray(out).save(D+f'art/{n}.png');print(n,out.shape[1]//16,'x',out.shape[0]//16,'odd cells',len(bad))
    H,W=out.shape[:2];z=2;p=Image.fromarray(out).resize((W*z,H*z),0);d=ImageDraw.Draw(p)
    for c in range(0,W//16,5):d.line((c*32,0,c*32,H*z),fill=(0,120,255));[d.text((c*32+2,q*32+1),str(c),fill=(0,255,0)) for q in range(0,64,15)]
    for c in range(0,H//16,5):d.line((0,c*32,W*z,c*32),fill=(0,120,255));[d.text((q*32+2,c*32+11),str(c),fill=(0,255,0)) for q in range(0,W//16,25)]
    p.save(D+f'v_{n}.png')
o=np.argsort(-cnt)[:60];q=np.zeros((5*20,12*20,3),np.uint8)
for i,j in enumerate(o):q[i//12*20:i//12*20+16,i%12*20:i%12*20+16]=snap(bank[j]).reshape(16,16,3)
Image.fromarray(q).resize((960,400),0).save(D+'top.png');np.save(D+'art/top.npy',np.stack([snap(bank[j]).reshape(16,16,3) for j in o]));print(cnt[o].tolist())
