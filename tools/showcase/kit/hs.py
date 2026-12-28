"""hs.py <folder> <name> <npy:from:to> ... : stitches one sideways area (camera moves only sideways) -> <name>_pos.npy (x per frame), <name>.png (middle value of all visits), <name>_v.png (white = the same in all visits: not a far background)"""
import sys,numpy as np,warnings
from PIL import Image
from scipy.ndimage import uniform_filter
warnings.simplefilter('ignore');D='C:/mvr_video/yt/'+sys.argv[1]+'/';n=sys.argv[2];W=5000;T0=44;OX=600
def feat(f):g=f.astype(np.float32).sum(2)/3;return np.clip((g-uniform_filter(g,15))/40,-1,1)
S=np.zeros((240,W),np.float32);C=np.zeros((240,W),np.float32);odd=[];fr=[];pos=[];x=0;last=0
for a in sys.argv[3:]:
    k,i0,i1=a.split(':');F=np.load(D+k+'.npy',mmap_mode='r')
    for i in range(int(i0),int(i1)):
        f=np.asarray(F[i]);q=feat(f)
        if fr:
            def cost(xx,st):
                s=slice(OX+xx,OX+xx+416);N=C[T0:236:st,s][:, ::st]>0
                u=S[T0:236:st,s][:, ::st];w=q[T0:236:st,::st];t=(np.maximum(np.abs(u),np.abs(w))>.35)&N;return 1-((np.abs(u-w)<.3)&t).sum()/max(1,t.sum()) if N.mean()>.35 else 9
            # step from the frame before, then settle on the map
            def step(d,st):
                u,w=(prev[T0:236:st,max(0,d):416+min(0,d)],q[T0:236:st,max(0,-d):416-max(0,d)]);u=u[:, ::st];w=w[:, ::st];t=np.maximum(np.abs(u),np.abs(w))>.35;return 1-((np.abs(u-w)<.3)&t).sum()/max(1,t.sum())+.0002*abs(d)
            d=min((step(d,3),d) for d in range(-90,91))[1];d=min((step(e,1),e) for e in range(d-2,d+3))[1]
            c,b=min((cost(xx,1)+.01*abs(xx-x-d),xx) for xx in range(x+d-3,x+d+4))
            if c>.5:odd.append(f'{k}{i}:{c:.2f}')
            last=max(-40,min(40,b-x));x=b
        prev=q;s=slice(OX+x,OX+x+416);w=np.minimum(C[:,s],6);S[:,s]=(S[:,s]*w+q)/(w+1);C[:,s]+=1;fr.append(f);pos.append((ord(k),i,x))
P=np.array(pos);m=P[:,2].min();P[:,2]-=m;w=P[:,2].max()+416;np.save(D+n+'_pos.npy',P);print(n,len(odd),'odd',odd[::max(1,len(odd)//12)],'width',w,w/16,'frames',len(P))
o=np.zeros((240,w,3),np.uint8);v=np.zeros((240,w),np.uint8)
for x0 in range(0,w,64):
    x1=min(w,x0+64);L=[]
    for f,(k,i,x) in zip(fr,P):
        if x<x1 and x+416>x0:
            c=np.full((240,x1-x0,3),np.nan,np.float32);a=max(x,x0);b=min(x+416,x1);c[:,a-x0:b-x0]=f[:,a-x:b-x];L.append(c)
    L=np.stack(L[::max(1,len(L)//50)]);med=np.nanmedian(L,0);o[:,x0:x1]=np.nan_to_num(med);d=np.nanmean((np.abs(L-med).max(3)<24)|np.isnan(L[...,0]),0);v[:,x0:x1]=(d*255)
Image.fromarray(o).save(D+n+'.png');Image.fromarray(v).save(D+n+'_v.png')
