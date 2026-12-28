"""hs2.py <folder> <name> <reference map png, on the grid> : after hs.py: every frame's place is locked to the 16-pixel tile grid (which shift makes most of its cells known tiles of the reference), then the map is put together again"""
import sys,numpy as np,warnings
from PIL import Image
warnings.simplefilter('ignore');D='C:/mvr_video/yt/'+sys.argv[1]+'/';n=sys.argv[2];g=lambda a:a.astype(np.float32).sum(-1)/3
def cells(G,p):
    w=(G.shape[1]-p)//16;c=G[48:240,p:p+w*16].reshape(12,16,w,16).transpose(0,2,1,3).reshape(-1,256);return c
def code(c):c=c.reshape(-1,8,2,8,2).mean((2,4)).reshape(len(c),-1);s=c.std(1);k=s>18;c=(c[k]-c[k].mean(1,keepdims=True))/s[k,None]/8;return c
R=code(cells(g(np.asarray(Image.open(D+sys.argv[3]))),0));U,c=np.unique(np.round(R*24).astype(np.int8),axis=0,return_counts=True);U=U[np.argsort(-c)[:260]].astype(np.float32);U/=np.linalg.norm(U,axis=1,keepdims=True);
RG=g(np.asarray(Image.open(D+sys.argv[3])));cnt=np.stack([((code(cells(RG,p_))@U.T)>.93).sum(0) for p_ in range(16)]);WT=np.clip(cnt[0]-cnt[1:].max(0),0,None)/np.maximum(cnt[0],1);WT[cnt[0]<2]=0;U=U[WT>.5];WT=WT[WT>.5];print('telling tiles',len(U))
P=np.load(D+n+'_pos.npy').copy();SS=[];out=[];off=0;F={}
for k,i,x in P:
    F.setdefault(k,np.load(D+chr(k)+'.npy',mmap_mode='r'));G=g(np.asarray(F[k][i]));S=[]
    for p in range(16):C=code(cells(G,p));S.append(round(float(((C@U.T>.9)*WT).max(1).sum()),1))
    p=int(np.argmax(S));s=sorted(S)[::-1];want=(-p)%16      # a cell starts at screen x p -> map x = -p (mod 16)
    if s[0]>=1.3*s[1]+2:d=(want-(x+off))%16;d=d-16 if d>8 else d;off+=d;ok=1
    else:ok=0
    out.append((k,i,x+off,ok,s[0],s[1]));SS.append(S)
O=np.array(out);print(O[::14,4:6].tolist());print(n,'sure',O[:,3].mean().round(2),'drift',off,'width',(O[:,2].max()+416)/16,'min',O[:,2].min());
O=O[:,:4].round().astype(int);ok=np.nonzero(O[:,3])[0];offs=O[:,2]-P[:,2];keep=np.zeros(len(O),bool)
for j in range(len(O)):
    a=ok[ok<=j];b=ok[ok>=j];oa=offs[a[-1]] if len(a) else offs[b[0]];ob=offs[b[0]] if len(b) else oa
    if not O[j,3] and oa!=ob:
        r=max(range(min(oa,ob),max(oa,ob)+1),key=lambda q:SS[j][(-(P[j,2]+q))%16]);
        if SS[j][(-(P[j,2]+r))%16]>=.8*max(SS[j]):keep[j]=True;O[j,2]=P[j,2]+r
        continue
    if O[j,3] or oa==ob or j<ok[0]:keep[j]=True;O[j,2]=P[j,2]+(oa if not O[j,3] else offs[j])
Q=O[keep][:,:3];SU=O[keep][:,3];Q[:,2]-=round(Q[:,2].min()/16)*16;print('kept',keep.mean().round(2));np.save(D+n+'_pos2.npy',Q);np.save(D+n+'_su.npy',SU);w=int(Q[:,2].max())+416
# second pass: unsure frames against what the sure ones show
for _ in range(3):
    if (SU==1).all():break
    R0=np.zeros((240,w,3),np.float32);N0=np.zeros((240,w),np.float32)
    for (k,i,x),su in zip(Q,SU):
        if su:b=min(416,w-x);R0[:,x:x+b]+=F[k][i][:,:b];N0[:,x:x+b]+=1
    R0/=np.maximum(N0,1)[...,None];T0=g(R0);TX=np.abs(T0-np.roll(T0,1,1))+np.abs(T0-np.roll(T0,1,0))>40;n0=0
    for j in np.nonzero(SU==0)[0]:
        k,i,x=Q[j];G=g(np.asarray(F[k][i]));best=(0,0)
        for d in range(-26,27):
            a=x+d
            if a<0 or a+416>w:continue
            m=TX[48:,a:a+416]&(N0[48:,a:a+416]>0)
            if m.sum()<4000:continue
            c=(np.abs(T0[48:,a:a+416]-G[48:])<26)[m].mean();best=max(best,(c,d))
        if best[0]>.6:Q[j,2]+=best[1];SU[j]=1;n0+=1
    print('second pass',n0,'left',int((SU==0).sum()))
if len(SU)>(SU==1).sum()>8:Q=Q[SU==1];SU=SU[SU==1]
np.save(D+n+'_pos2.npy',Q);np.save(D+n+'_su.npy',SU)

o=np.zeros((240,w,3),np.uint8)
for x0 in range(0,w,64):
    x1=min(w,x0+64);L=[];only=((SU==1)&(Q[:,2]<=x0)&(Q[:,2]+416>=x1)).sum()>=3
    for (k,i,x),su in zip(Q,SU):
        if x<x1 and x+416>x0 and (su or not only):c=np.full((240,x1-x0,3),np.nan,np.float32);a=max(x,x0);b=min(x+416,x1);h=F[k][i].astype(np.float32);h[4:46,6:74]=np.nan;h[4:40,284:404]=np.nan;c[:,a-x0:b-x0]=h[:,a-x:b-x];L.append(c)
    if L:o[:,x0:x1]=np.nan_to_num(np.nanmedian(np.stack(L[::max(1,len(L)//50)]),0),nan=1)
Image.fromarray(o).save(D+n+'2.png')
