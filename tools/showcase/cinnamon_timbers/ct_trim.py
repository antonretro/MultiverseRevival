import numpy as np,pickle
from PIL import Image
from scipy import ndimage as nd
from ct_decor import W,L
import ct_merge as MG
A=pickle.load(open('kit_art.pkl','rb'))
def outside(col,dark,seeds):   # everything reachable from the seeds without crossing the outline (4-connected)
    free=~dark;lab,n=nd.label(free);ids={lab[y,x] for y,x in seeds if free[y,x]};return np.isin(lab,list(ids-{0}))
def consensus(places,w,h,own=None):   # exact places of one drawing, upright
    S=np.full((len(places),h,w,3),-1,int)
    for k,(x,y,fx,fy) in enumerate(places):
        a=np.full((h,w,3),-1,int);y0,x0=max(0,-y),max(0,-x);t=W[max(0,y):min(240,y+h),max(0,x):x+w];a[y0:y0+t.shape[0],x0:x0+t.shape[1]]=t;a=a[:,::-1] if fx else a;S[k]=a[::-1] if fy else a
    val=S[...,0]>=0;best=np.zeros((h,w),int);col=np.zeros((h,w,3))
    for k in range(len(S)):
        d=(np.abs(S-S[k]).sum(3)<60)&val&val[k];c=d.sum(0);m=c>best;col[m]=((S*d[...,None]).sum(0)/np.maximum(c,1)[...,None])[m];best=np.maximum(best,c)
    return col,best
def pal(im,k,keep=()):
    m=im[...,3]>0;X=im[m][:,:3];rng=np.random.default_rng(3);C=[np.array([14,10,10.])]
    while len(C)<k:
        d=np.min([((X-c)**2).sum(1) for c in C],0);C.append(X[rng.choice(len(X),p=d/d.sum())])
    C=np.array(C)
    for _ in range(25):
        i=((X[:,None]-C[None])**2).sum(2).argmin(1);C=np.array([X[i==j].mean(0) if (i==j).any() else C[j] for j in range(k)])
    o=im.copy();o[m,:3]=C[((X[:,None]-C[None])**2).sum(2).argmin(1)];return o
out={}
if __name__!="__main__":A={}
if __name__=='__main__':
    crop={'canopy':(-1,-14,132,33),'cluster':(-1,0,60,66),'bush':(-1,7,65,36),'swirl':(-3,0,37,69),'curl':(-5,0,31,33)}
    for n,(p,(ml,mt,w,h),pos) in A.items():
        x0,y0,x1,y1=crop[n];q=p[mt+y0:mt+y1,ml+x0:ml+x1].copy();H,Wd=q.shape[:2];dark=q[...,:3].sum(2)<(118 if n=='curl' else 92);dark=nd.binary_closing(np.pad(dark,1),iterations=1)[1:-1,1:-1]
        up=n=='bush';seeds=[(y,x) for y in range(H) for x in (0,Wd-1)]+[((0 if up else H-1),x) for x in range(Wd)]
        if n=='canopy':seeds=[s for s in seeds if s[0]>4]
        if n=='cluster':seeds=[s for s in seeds if s[0]>18 or s[1]==0]
        o=outside(q,dark,seeds);a=~o
        if n=='canopy':
            blk=q[...,:3].sum(2)<92;lab,k=nd.label(blk,np.ones((3,3)));z=nd.sum(blk,lab,range(1,k+1));blk=np.isin(lab,[i+1 for i,v in enumerate(z) if v>14]);a=np.zeros_like(blk)
            for x in range(Wd):
                ys=np.where(blk[:,x])[0]
                if len(ys):a[:ys.max()+1,x]=1
        core=nd.binary_opening(np.pad(a,2,mode='edge'),iterations=2)[2:-2,2:-2];a=a&nd.binary_dilation(core,iterations=2);lab,k=nd.label(a);a=lab==1+int(np.argmax(nd.sum(a,lab,range(1,k+1))));q[...,3]=a*255
        out[n]=pal(q,12)
    f=[(k,L.decor[k]) for k in (8,10,38,39,40,43,44,47,48,49,50,51,22,20)]
    # line the flowers up on one of them
    ref=W[int(6*16):int(6*16)+36,int(75*16)-2:int(75*16)+34]
    def align(ref,b,sr=14,gx=1,gy=1,ox=0,oy=0,flips=((0,0),)):
        h,w=ref.shape[:2];best=None;cx,cy=int(b[0]*16),int(b[2]*16)
        for y in range(max(0,cy-sr),min(240-h,cy+sr)):
            for x in range(max(0,cx-sr),cx+sr):
                if (x-ox)%gx or (y-oy)%gy:continue
                t=W[y:y+h,x:x+w]
                for fx,fy in flips:
                    r=ref[:,::-1] if fx else ref;r=r[::-1] if fy else r;g=(np.abs(t-r).sum(2)<60).mean()
                    if best is None or g>best[0]:best=(round(float(g),2),x,y,fx,fy)
        return best
    fp=[align(ref,b,24,8,8,int(75*16)-2,96,((0,0),(1,0),(0,1),(1,1))) for _,b in f];print('flowers',[(k,)+p for (k,_),p in zip(f,fp)])
    pickle.dump([p[1:] for p in fp],open('flowers.pkl','wb'))
    sg=W[int(6.7*16):int(6.7*16)+40,int(64.2*16):int(64.2*16)+40];sp=align(sg,L.decor[0],20);pl=W[176:176+34,int(72.6*16):int(72.6*16)+22];pp=align(pl,L.decor[32],16);print('sign',sp,'plant',pp)
    def small(n,places,w,h,k,thr=150,minc=2,close=1):
        c,b=consensus(places,w,h);dark=(c.sum(2)<thr)&(b>=minc);dark=nd.binary_closing(np.pad(dark,1),iterations=close)[1:-1,1:-1];sd=[(y,x) for y in range(h) for x in(0,w-1)]+[(y,x) for y in(0,h-1) for x in range(w)]
        a=~outside(c,dark,sd);a=nd.binary_opening(np.pad(a,2),iterations=1)[2:-2,2:-2]|(a&dark);lab,q=nd.label(a);sz=nd.sum(a,lab,range(1,q+1));a=np.isin(lab,[i+1 for i,s in enumerate(sz) if s>25]);out[n]=pal(np.dstack([c,a*255]),k)
    small('flower',[p[1:] for p in fp if p[0]>.6],36,36,12,thr=92,minc=4)
    F=np.load('ct10.npy',mmap_mode='r');P=np.load('ct10_pos.npy').round().astype(int)
    BRN=np.array([72,50,36]);RED=np.array([105,23,13])
    def solo(img,bases,t,keep=20,op=0):
        m=np.min([np.abs(img-q).sum(2) for q in bases],0)>t
        if op:m=nd.binary_opening(np.pad(m,2),iterations=op)[2:-2,2:-2]
        m=nd.binary_closing(np.pad(m,3),iterations=1)[3:-3,3:-3];m=nd.binary_fill_holes(m);lab,q=nd.label(m,np.ones((3,3)));z=nd.sum(m,lab,range(1,q+1));return np.isin(lab,[i+1 for i,v in enumerate(z) if v>=keep])
    def shot(i,x,y,w,h):return np.asarray(F[i][y-P[i,1]:y-P[i,1]+h,x-P[i,0]:x-P[i,0]+w]).astype(float)
    s2=W[107:147,1027:1069].astype(float);dk=nd.binary_closing(np.pad(s2.sum(2)<122,2),iterations=1)[2:-2,2:-2];sd=[(y,x) for y in range(40) for x in(0,41)]+[(y,x) for y in(0,39) for x in range(42)]
    a=~outside(s2,dk,sd);a[20:,:12]=0;a[37:]=0
    for x in range(1,22):                       # the arrow's tail: everything between its upper and lower outline
        ys=np.where(dk[:26 if x>4 else 21,x])[0]
        if len(ys)>1:a[ys.min():ys.max()+1,x]=1
    a=nd.binary_opening(np.pad(a,2),iterations=1)[2:-2,2:-2]|(a&dk);a[:26]=nd.binary_fill_holes(nd.binary_closing(np.pad(a[:26],6),iterations=5))[6:-6,6:-6]&~outside(s2,dk|a,[(y,x) for y in range(40) for x in(41,)]+[(0,x) for x in range(42)])[:26];lab,q=nd.label(a);a=lab==1+int(np.argmax(nd.sum(a,lab,range(1,q+1))));out['sign']=pal(np.dstack([s2,a*255]),14)
    pl=W[176:210,2425:2447].astype(float);pm=solo(pl,[BRN],42,12);pm[:,:7]=0;pm[31:]=0;out['plant']=np.dstack([pl,pm*255])
    fn=shot(150,990,184,38,24);fm=solo(fn,[BRN],20,12);fm[:,31:]=0;out['fence']=np.dstack([fn,fm*255])
    pickle.dump(dict(art=out,sign=[(int(64.2*16),int(6.7*16)),sp[1:3]],plant=[(int(72.6*16),176),pp[1:3]]),open('kit_final.pkl','wb'))
    im=Image.new('RGB',(1300,620),(60,90,200));x=y=0
    for n,p in out.items():
        t=Image.fromarray(np.clip(p+.5,0,255).astype(np.uint8),'RGBA').resize((p.shape[1]*3,p.shape[0]*3),0)
        if x+t.width>1300:x=0;y+=205
        im.paste(t,(x,y),t);x+=t.width+10
    im.save('kit2.png')
