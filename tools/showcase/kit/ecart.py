"""ecart.py : Entangled Citadel's castle, finished: doubtful cells are replaced by the same tile seen clearly somewhere else, everything on a small palette -> art/A.png, B.png, C.png (see-through sky)"""
import numpy as np,os
from PIL import Image,ImageDraw
from scipy.cluster.vq import kmeans2
D='C:/mvr_video/yt/ec/';os.makedirs(D+'art',exist_ok=True)
SKY=dict(A=[(255,175,105),(255,228,207)],B=[(5,35,50),(175,183,187),(90,110,118)],C=[(5,5,33),(175,172,180),(90,90,108)])
def cut(a):h,w=a.shape[:2];return a[:h//16*16,:w//16*16].reshape(h//16,16,w//16,16,-1).transpose(0,2,1,3,4)
M={n:np.asarray(Image.open(D+n+'2.png')).astype(np.float32) for n in 'ABC'};FG={n:np.asarray(Image.open(D+n+'_fg.png')).astype(np.float32) for n in 'ABC'};AG={n:np.load(D+n+'_ag.npy') for n in 'ABC'}
def far(n,m):return np.min([np.abs(m-np.array(s,np.float32)).max(-1) for s in SKY[n]],0)
# tiles seen clearly: every pixel of the castle sure
bank=[];src=[]
for n in 'ABC':
    f=cut(FG[n]);m=cut(M[n]);a=cut(AG[n][...,None])[...,0];d=cut(far(n,M[n])[...,None])[...,0]
    good=((a>.72)|(d<40)).mean((2,3))>.985
    for y,x in zip(*np.nonzero(good)):
        if y<3 and True:pass
        t=f[y,x].reshape(-1,4)
        if (t[:,3]>0).mean()>.12:bank.append(t);src.append((n,int(x),int(y)))
bank=np.array(bank);u,idx=np.unique((bank//24).astype(np.uint8).reshape(len(bank),-1),axis=0,return_index=True);bank=bank[idx];src=[src[i] for i in idx];print('clear tiles',len(bank))

sm=lambda t:t.reshape(-1,4,4,4,4,t.shape[-1]).mean((2,4)).reshape(len(t),-1) if t.ndim==4 else None
BP=np.where(bank[...,3:]>0,bank[...,:3],0).reshape(-1,16,16,3).astype(np.float32);BPS=BP.reshape(-1,4,4,4,4,3).mean((2,4)).reshape(len(bank),-1)
BA=bank[...,3]>0;BC=bank[...,:3];ROW=np.array([s[2] for s in src])
out={}
for n in 'ABC':
    f=FG[n].copy();a=AG[n];d=far(n,M[n]);bad=0;left=[]
    H,W=a.shape
    for y in range(15):
        for x in range(W//16):
            s=(slice(y*16,y*16+16),slice(x*16,x*16+16));dd=d[s].ravel();aa=a[s].ravel()
            if ((aa<.72)&(dd>=40)).mean()<=.02:continue
            if (f[s][...,3]>0).mean()<.3 and y>2:left.append((x,y,0));continue          # mostly sky: the crumbs go below
            m=M[n][s].reshape(-1,3);w=.15+aa;pick=(ROW==y) if y<3 else (ROW>=3)
            m0=np.where(dd[:,None]<40,0,m).reshape(16,16,3).reshape(4,4,4,4,3).mean((1,3)).ravel();e=np.abs(BPS-m0).sum(1);e[~pick]=1e9;K_=np.argsort(e)[:60]
            c_=np.where(BA[K_],np.minimum(np.abs(BC[K_]-m).max(2),90),np.where(dd<40,0,60))*w;c=np.full(len(BA),999.);c[K_]=c_.sum(1)/w.sum();c[~pick]=999;k=int(c.argmin())
            if c[k]<24:f[s]=bank[k].reshape(16,16,4);bad+=1
            else:left.append((x,y,int(c[k])))
    from scipy import ndimage as nd
    a_=f[...,3]>0;l,c=nd.label(nd.binary_dilation(a_,iterations=2));z=nd.sum(a_,l,range(1,c+1));q=np.concatenate([[False],z<110])[l]&a_;f[q]=0        # crumbs
    a_=f[...,3]>0;l,c=nd.label(~a_);z=nd.sum(~a_,l,range(1,c+1));h_=np.concatenate([[False],z<26])[l]&~a_
    if h_.any():ix=nd.distance_transform_edt(~a_,return_distances=False,return_indices=True);f[h_]=f[ix[0][h_],ix[1][h_]]                             # pin holes
    out[n]=f;print(n,'filled',bad,'left',len(left),left[:60])
P=np.concatenate([f[48:][f[48:,:,3]>0][:,:3] for f in out.values()]);rng=np.random.default_rng(1);C,_=kmeans2(P[rng.choice(len(P),30000)],28,seed=3,minit='++');Q=np.concatenate([f[:48][f[:48,:,3]>0][:,:3] for f in out.values()]);C2,_=kmeans2(Q[rng.choice(len(Q),20000)],48,seed=3,minit='++');print(C.round().astype(int).tolist())
for n,f in out.items():
    for rows,K in((slice(48,240),C),(slice(0,48),C2)):
        r=f[rows].reshape(-1,4);
        for i in range(0,len(r),50000):r[i:i+50000,:3]=K[((r[i:i+50000,None,:3]-K[None])**2).sum(2).argmin(1)]
        f[rows]=r.reshape(f[rows].shape)
    f[f[...,3]==0]=0;Image.fromarray(f.round().astype(np.uint8)).save(D+f'art/{n}.png')
for n in 'ABC':
    p=Image.open(D+f'art/{n}.png');W=p.width;k=-(-W//800);o=Image.new('RGB',(1600,k*496),(255,0,255));d=ImageDraw.Draw(o)
    for i in range(k):
        r=p.crop((i*800,0,min(W,i*800+800),240));r=r.resize((r.width*2,480),0);o.paste(r,(0,i*496+14),r)
        for c in range(i*50,min(W//16,i*50+50),5):d.text(((c-i*50)*32,i*496+1),str(c),fill=(255,255,255));d.line(((c-i*50)*32,i*496+14,(c-i*50)*32,i*496+494),fill=(0,90,255))
        for y in range(0,15,5):d.line((0,i*496+14+y*32,1600,i*496+14+y*32),fill=(0,90,255))
    o.save(D+f'v{n}.png')
