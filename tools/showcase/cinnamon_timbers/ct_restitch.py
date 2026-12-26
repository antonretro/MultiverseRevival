import numpy as np,ct_layout as L
from PIL import Image
F=np.load('ct10.npy',mmap_mode='r');P=np.load('ct10_pos.npy').round().astype(int);sp=np.abs(np.diff(P[:,0]));sp=np.maximum(np.r_[0,sp],np.r_[sp,0])
WW=2752;out=np.zeros((240,WW,3),np.uint8);kind=np.zeros(WW,int);old=np.asarray(Image.open('ct10_world.png'))[2:242]
def hud(i):
    m=np.ones((240,426),bool);m[:20,4:66]=0;m[20:36,18:66]=0;m[:36,284:]=0;m[34:44,340:]=0;m[2:40,176:236]=0
    if i<48:m[196:222]=0
    if 78<i<150:m[196:222]=0
    m[:,:6]=0;m[:,416:]=0;return m
S=[i for i in range(12,430) if sp[i]<=1];M=[i for i in range(12,430) if 1<sp[i]<=8]
for x0 in range(0,WW,32):
    for lim,U in ((1,S),(2,M),(3,list(range(12,430)))):
        V=[i for i in U if P[i,0]<=x0-6 and x0+32<=P[i,0]+416]
        if lim<3 and len(V)<2:V=[i for i in U if P[i,0]<x0+26 and x0+6<P[i,0]+420]
        if not V:continue
        V=V[::max(1,len(V)//24)];st=np.full((len(V),240,32,3),-1,np.int16)
        for k,i in enumerate(V):
            h=hud(i);a=max(x0,P[i,0]);b=min(x0+32,P[i,0]+426);dy=-P[i,1]
            fr=np.asarray(F[i][:, a-P[i,0]:b-P[i,0]]).astype(np.int16);mm=h[:,a-P[i,0]:b-P[i,0]]
            y=np.arange(240)+dy;ok=y<240;t=np.full((240,b-a,3),-1,np.int16);t[ok]=np.where(mm[y[ok]][...,None],fr[y[ok]],-1);st[k,:,a-x0:b-x0]=t
        ms=np.ma.masked_less(st,0);med=np.ma.median(ms,0).filled(-1);need=out[:,x0:x0+32].sum(2)==0;g=need&(med[...,0]>=0);out[:,x0:x0+32][g]=med[g].astype(np.uint8);kind[x0:x0+32]=np.where(kind[x0:x0+32]==0,lim,kind[x0:x0+32])
        if (out[:,x0:x0+32].sum(2)==0).mean()<.003:break
z=out.sum(2)==0;n=min(WW,old.shape[1]);out[:,:n][z[:,:n]]=old[:,:n][z[:,:n]]
Image.fromarray(out).save('sharp_world.png');print('blurry tiles',[x//16 for x in range(0,WW,32) if kind[x]==3])
o=Image.new('RGB',(1408,484*3));A=Image.fromarray(out)
for k,(a,b) in enumerate(((58,102),(100,144),(128,172))):o.paste(A.crop((a*16,0,b*16,240)).resize((1408,480),0),(0,k*484))
o.save('sharp.png')
