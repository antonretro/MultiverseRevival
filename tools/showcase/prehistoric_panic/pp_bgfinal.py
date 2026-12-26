"""one 512 px wide background: the stock forest picture recoloured + the treetops and clouds of the video"""
import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np
from PIL import Image
from scipy import ndimage as nd
from pp_fix import fix
z=np.load('C:/mvr_video/work/pp/bg_a.npz');o,c,s=z['o'],z['c'],z['s']
st=np.asarray(Image.open('C:/Users/Anthony/Downloads/Multiverse Revival/Data/Styles/SMW DEMO2/Sprite/FarBackgroundForestSMM2.png').convert('RGBA')).astype(float)
main=np.array([0,0,0]);u,n=np.unique(st[...,:3].reshape(-1,3),axis=0,return_counts=True);main=u[n.argmax()];print('stock colours',len(u),main)
V=(np.abs(o-np.array([5,146,31])).sum(2)>30)&(c>3);T=(np.abs(st[...,:3]-main).sum(2)>30)
best=[]
for dy in range(100,125):
    for dx in range(0,40):
        y=np.arange(165,300);x=np.arange(30,600);best.append(((V[165:300,30:600]==T[np.ix_(y-dy,(x-dx)%512)])[(c>3)[165:300,30:600]].mean(),dx,dy))
best.sort(reverse=True);print(best[:4]);_,dx,dy=best[0]
# stock colour -> video colour
H=512;im=np.zeros((H,512,3));yy,xx=np.mgrid[0:min(o.shape[0],400),0:o.shape[1]];ok=(c[:400]>3)&(s[:400]<12)&(yy>=165)
S=st[(yy-dy).clip(0,511),(xx-dx)%512][...,:3];cm={}
for q,k in zip(u,n):
    m=ok&(S==q).all(2);
    if m.sum()>25:cm[tuple(q)]=np.median(o[:400][m],0)
print('colours seen',len(cm),'of',len(u));K=np.array(list(cm));VV=np.array(list(cm.values()))
A=np.c_[K,np.ones(len(K))];M=np.linalg.lstsq(A,VV,rcond=None)[0]
for q in u:
    if tuple(q) not in cm:cm[tuple(q)]=np.r_[q,1]@M;
for q in u[:40]:print(q.astype(int),np.round(cm[tuple(q)]).astype(int),end=' | ')
rc=np.zeros((512,512,3))
for q in u:rc[(st[...,:3]==q).all(2)]=cm[tuple(q)]
# top part from the video, both copies folded to 512, snapped to its few colours
top=165;f=np.full((2,top,512,3),np.nan);w=np.zeros((2,top,512))
for k in(0,1):
    a=o[:top,k*512:(k+1)*512];f[k,:,:a.shape[1]]=a;w[k,:,:a.shape[1]]=np.where(c[:top,k*512:(k+1)*512]>3,c[:top,k*512:(k+1)*512]/(1+s[:top,k*512:(k+1)*512]),0)
pick=w.argmax(0);t=np.take_along_axis(f,pick[None,...,None],0)[0];have=w.max(0)>0
C=dict(pink=(238,190,186),cloud=(184,216,226),edge=(163,199,232),teal=(10,113,82),green=tuple(cm[tuple(main)]),eye=(96,124,180));cn=list(C);cv=np.array([C[k] for k in cn],float)
idx=np.abs(np.nan_to_num(t)[:,:,None]-cv[None,None]).sum(3).argmin(2);idx[~have]=-1
np.savez('C:/mvr_video/work/pp/bgparts.npz',rc=rc,idx=idx,t=np.nan_to_num(t),dx=dx,dy=dy)
v=cv[idx];v[idx<0]=(255,0,255);out=Image.new('RGB',(1540,1000));out.paste(Image.fromarray(v[90:].astype(np.uint8)).resize((1536,225),0),(0,0));out.paste(Image.fromarray(np.nan_to_num(t)[90:].astype(np.uint8)).resize((1536,225),0),(0,230));out.paste(Image.fromarray(rc.astype(np.uint8)),(0,470));out.save('C:/mvr_video/work/m.png')
