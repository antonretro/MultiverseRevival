"""maart.py: Mirrored Mansion's rooms as clean pixel art. Bright and dark version of a house wing are joined, every 16x16 cell becomes the average of all cells
that show the same tile, then a small palette -> yt/ma/art/<room>.png + a look with cell numbers yt/ma/v_<room>.png"""
import numpy as np,os
from PIL import Image,ImageDraw
from scipy.cluster.vq import kmeans2
D='C:/mvr_video/yt/ma/';os.makedirs(D+'art',exist_ok=True)
def rd(n,dy=0):
    a=np.asarray(Image.open(D+f'map/{n}.png').convert('RGB')).astype(np.float32);c=np.load(D+f'map/{n}.npz')['n'].astype(int);return a[dy:],c[dy:]
def join(n,m,y0):
    """the dark walk back shows parts the bright walk never did"""
    A,c=rd(n);B,k=rd(m);H=max(A.shape[0],y0+B.shape[0]);Z=np.zeros((H,A.shape[1],3),np.float32);N=np.zeros((H,A.shape[1]),int);Z[:A.shape[0]]=A;N[:A.shape[0]]=c
    s=(slice(y0,y0+B.shape[0]),slice(0,B.shape[1]));both=(N[s]>9)&(k>9)&(Z[s].sum(2)>240)&(B.sum(2)>60);f=np.median(B[both]/np.maximum(Z[s][both],1));print(n,'dark is',round(float(f),3))
    use=(k>0)&((N[s]<4)|(N[s]*4<k)&(N[s]<9));Z[s][use]=np.clip(B[use]/f,0,255);N[s][use]=k[use];return Z,N,f
M={};N={}
for n,m,y0 in(('h1','h1d',0),('h2','h2d',216)):
    Z,_,f=join(n,m,y0);A,c=rd(n);B,k=rd(m);M[n],N[n]=A.copy(),c
    X=A.copy();n_=c.copy();s=(slice(y0,y0+B.shape[0]),slice(0,B.shape[1]));u=k>0;X[s][u]=np.clip(B[u]/f,0,255);n_[s][u]=k[u];M[m],N[m]=X,n_
for n,dy in(('hall',4),('thw',10),('brk',0),('out',0),('goal',0)):M[n],N[n]=rd(n,dy)
M['brk'][:,1648:]=np.clip(M['brk'][:,1648:]/f,0,255)                         # its first room is the hall's end, walked in the dark
for n in M:h,w=(s//16*16 for s in M[n].shape[:2]);M[n],N[n]=M[n][:h,:w],N[n][:h,:w]
cut=lambda a:a.reshape(a.shape[0]//16,16,a.shape[1]//16,16,-1).transpose(0,2,1,3,4)
C={n:cut(M[n]) for n in M};K={n:cut(N[n][...,None])[...,0].min((2,3)) for n in M}
T=[];S=[]
for n in('h1','h2','h1d','h2d','hall','thw','brk'):
    for y,x in zip(*np.nonzero(K[n]>=6)):T.append(C[n][y,x].ravel());S.append((n,int(x),int(y)))
T=np.array(T);left=np.ones(len(T),bool);bank=[];cnt=[];small=T.reshape(-1,4,4,4,4,3).mean((2,4)).reshape(len(T),-1)
o=np.argsort([-K[n][y,x] for n,x,y in S])
for i in o:
    if not left[i]:continue
    k=np.nonzero(left&(np.abs(small-small[i]).max(1)<16))[0];d=np.abs(T[k]-T[i]);k=k[(np.percentile(d,97,axis=1)<34)&(d.mean(1)<9)];k=np.union1d(k,[i]);bank.append(np.median(T[k],0));cnt.append(len(k));left[k]=False
bank=np.array(bank);cnt=np.array(cnt);print('cells',len(T),'different',len(bank),'seen 3 times or more',int((cnt>2).sum()))
P=np.concatenate([b.reshape(-1,3) for b,c in zip(bank,cnt) for _ in range(min(c,6))]);r=np.random.default_rng(1);G,_=kmeans2(P[r.choice(len(P),60000)],40,seed=2,minit='++');G=np.concatenate([G,[[0,0,0],[255,255,255]]]);print(sorted(G.round().astype(int).tolist()))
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
            s=t.reshape(4,4,4,4,3).mean((1,3)).ravel();e=np.abs(bs-s).sum(1)-(often*120);k=np.argsort(e)[:40];d=np.array([np.percentile(np.abs(bank[j]-t),92)+np.abs(bank[j]-t).mean()-min(24,9*np.log2(cnt[j])) for j in k]);j=k[d.argmin()]
            if d.min()<46:t=bank[j]
            elif n!='out':bad.append((x,y))
            out[y*16:y*16+16,x*16:x*16+16]=t.reshape(16,16,3)
    out=snap(out).round().astype(np.uint8);Image.fromarray(out).save(D+f'art/{n}.png');np.save(D+f'art/{n}_n.npy',N[n]);print(n,out.shape[1]//16,'x',out.shape[0]//16,'odd cells',len(bad))
    H,W=out.shape[:2];z=2;p=Image.fromarray(out).resize((W*z,H*z),0);d=ImageDraw.Draw(p)
    for c in range(0,W//16,5):d.line((c*32,0,c*32,H*z),fill=(0,120,255));d.text((c*32+2,1),str(c),fill=(0,255,0))
    for c in range(0,H//16,5):d.line((0,c*32,W*z,c*32),fill=(0,120,255));d.text((2,c*32+1),str(c),fill=(0,255,0))
    p.save(D+f'v_{n}.png')
