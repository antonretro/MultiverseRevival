import numpy as np
from PIL import Image
L=lambda n:(lambda d:(d['im'],d['t'],d['c']))(np.load(f'bg_{n}.npz'))
A,At,_=L('A');B,Bt,_=L('B');C,Ct,_=L('C')
near=lambda a,c,t:np.abs(a-np.array(c)).sum(-1)<t
# gradient: per row, the mode colour of the sky (from layer B's fold, away from hills)
grad=np.zeros((240,3))
for y in range(240):
    px=np.concatenate([A[y][(At[y]>3)],B[y][(Bt[y]>3)]]);ok=(px[:,0]>195)&(px[:,2]<60)&(px[:,1]>50);px=px[ok] if 36<=y<112 and ok.sum()>40 else px[:0]
    if len(px):
        k=(px//8).astype(int);k=k[:,0]*1024+k[:,1]*32+k[:,2];u,c=np.unique(k,return_counts=True);grad[y]=np.median(px[k==u[c.argmax()]],0)
ys=[y for y in range(240) if grad[y].sum()>0]
for y in range(240):
    if grad[y].sum()==0:grad[y]=grad[min(ys,key=lambda q:abs(q-y))]
# bands of equal colour (the original has steps)
a=np.repeat(grad[:,None],512,1).copy();sun=A[46:112,146:280].copy();d=np.abs(sun-grad[46:112][:,None]).sum(2)
m=(d>45)&(sun.sum(2)>200)&(At[46:112,146:280]>5);a[46:112,146:280][m]=sun[m]
DR=np.median(B[132:142][Bt[132:142]>5],0);BR=np.median(C[196:204][Ct[196:204]>5],0);prev=146;print('dark red',DR.round(),'brown',BR.round())
def layer(src,t,base,rows_top,rows_bot,extra):
    out=np.zeros((240,512,4));g=near(src,grad[:,None],70)
    return g
# B: top cloud edge and bottom hills
b=np.zeros((240,512,4));isg=near(B,grad[:,None],85)|(B.sum(2)>560)&(B[...,2]>150)|(Bt<3)
last=0
for x in range(512):
    col=~isg[:,x]
    # top: longest filled run from above, holes allowed
    ys=[y for y in range(20,46) if col[y]];top=max(ys) if ys else None
    b[:,x,3]=0
    if top is not None:last=top
    b[:last+1,x,3]=255;b[:last+1,x,:3]=np.where(((Bt[:last+1,x]>3)&(np.arange(last+1)>=16))[:,None],B[:last+1,x],DR)
    ys=[y for y in range(104,136) if col[y] and col[min(y+1,239)]];bot=min(ys) if ys else 124
    b[bot:,x,3]=255;b[bot:,x,:3]=np.where(((Bt[bot:,x]>3)&(np.arange(bot,240)<141))[:,None],B[bot:,x],DR)
c=np.zeros((240,512,4));isr=near(C,DR,45)|(Ct<3)
for x in range(512):
    ys=[y for y in range(141,160) if not isr[y,x] and C[y,x].sum()>150];s=min(ys) if ys else None
    if s is None:s=prev
    prev=s;c[s:,x,3]=255;c[s:,x,:3]=np.where(((Ct[s:,x]>3)&(np.arange(s,240)<181))[:,None],C[s:,x],BR)
def fixcols(l,h,lim,part):      # a column whose edge jumps away from its neighbours takes the nearest good column
    med=np.array([np.median([h[(x+k)%512] for k in range(-4,5)]) for x in range(512)]);bad=np.abs(h-med)>lim
    for x in np.where(bad)[0]:
        for k in range(1,12):
            for q in((x-k)%512,(x+k)%512):
                if not bad[q]:l[part,x]=l[part,q];bad[x]=False;break
            if not bad[x]:break
hb=np.array([np.argmax(b[60:,x,3]>0)+60 for x in range(512)]);fixcols(b,hb,3,slice(60,240))
ht=np.array([np.argmax(b[:60,x,3]==0) for x in range(512)]);fixcols(b,ht,3,slice(0,60))
for x in range(238,264):
    v=c[156:168,x-64].copy();m=(np.abs(v[:,:3]-BR).sum(1)>40);c[156:168,x][m]=v[m]
def snap(im,k,fixed):
    m=im[...,3]>0;X=im[m][:,:3];rng=np.random.default_rng(2);S=X[rng.choice(len(X),min(6000,len(X)),False)];Cn=[np.array(f,float) for f in fixed]
    while len(Cn)<k:
        D=np.min([((S-q)**2).sum(1) for q in Cn],0);Cn.append(S[rng.choice(len(S),p=D/D.sum())])
    Cn=np.array(Cn)
    for _ in range(20):
        i=((S[:,None]-Cn[None])**2).sum(2).argmin(1);Cn=np.array([S[i==j].mean(0) if (i==j).any() and j>=len(fixed) else Cn[j] for j in range(k)])
    # drop odd colours: grey/black/white/blue/green leftovers become the base
    good=[(q[0]>=q[1]>=q[2]-6) and q.sum()>90 and not(abs(q[0]-q[2])<25 and q.sum()>200) for q in Cn];Cn=Cn[good];Y=((im[...,None,:3]-Cn[None,None])**2).sum(3).argmin(2);o=im.copy();o[...,:3]=np.where(m[...,None],Cn[Y],0);bad=m&(np.abs(im[...,:3]-Cn[Y]).sum(2)>70);o[bad,:3]=fixed[0];return o
b=snap(b,9,[DR]);c=snap(c,8,[BR,DR])
def speck(o,base,y0,y1):   # single stray pixels inside the flat part
    for y in range(y0,y1):
        for x in range(512):
            if o[y,x,3] and np.abs(o[y,x,:3]-base).sum()>25:
                n=sum(np.abs(o[(y+dy)%240,(x+dx)%512,:3]-o[y,x,:3]).sum()<60 for dy in(-1,0,1) for dx in(-1,0,1) if dy or dx)
                if n==0:o[y,x,:3]=base
speck(b,DR,0,18);speck(b,DR,126,141);speck(c,BR,150,181)
u=lambda q:np.clip(q+.5,0,255).astype(np.uint8)
aa=np.dstack([a,np.full((240,512),255)]);np.savez('bg_final.npz',a=u(aa),b=u(b),c=u(c));full=aa[...,:3].copy()
for l in(b,c):full=np.where(l[...,3:]>0,l[...,:3],full)
Image.fromarray(u(np.vstack([full]+[np.where(l[...,3:]>0,l[...,:3],(60,90,200)) for l in(b,c)]))).resize((1024,1440),0).save('bg_final.png')
