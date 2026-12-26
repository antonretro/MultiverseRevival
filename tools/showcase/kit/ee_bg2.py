"""second look at the hills, now that it is known where the stage is: every sighting that is not stage counts"""
import sys;sys.path.insert(0,'C:/mvr_video/work/kit')
from ee_art import *
L=[[] for _ in range(512)];T=[np.zeros((240,512,3)),np.zeros((240,512))]
for P,cut,off in((P1,'ee/cut1.npz',0),(P2,'ee/cut2.npz',S)):
    with np.load(R+cut) as z:f=z['f']
    for i in list(P)[::4]:
        X=P[i];x=np.arange(8,418);x=x[x+X<f.shape[1]];a=np.asarray(F[i])[:,x].astype(float);q=f[:,x+X]<.25;q[:44,x<112]=0;q[:44,x>320]=0;q[190:216]=0 if i%2 else q[190:216];c=(x+int(round(X*.5))+off)%512
        d=np.abs(a-BG[:,c]).sum(2);q&=(d<150)&(a.max(2)<245);T[0][:,c]+=a*q[...,None];T[1][:,c]+=q
b=T[0]/np.maximum(T[1],1)[...,None];n=T[1]>2;print('seen',n.mean());ix=nd.distance_transform_edt(~n,return_distances=False,return_indices=True);b=b[ix[0],ix[1]]
np.savez_compressed(R+'ee/bg2.npz',bg=b.astype(np.uint8));Image.fromarray(b.astype(np.uint8)).resize((1024,480),0).save(R+'m.png')
m=np.stack([nd.median_filter(b[...,k],size=11,mode='wrap') for k in range(3)],2);dark=(m[...,0]<90)&(m[...,1]<125);bad=dark&((b[...,2]>b[...,1]+12)|(b.sum(2)>m.sum(2)+190));bad=nd.binary_dilation(bad)&dark&(np.abs(b-m).sum(2)>24);b[bad]=m[bad]
np.savez_compressed(R+'ee/bg2.npz',bg=b.astype(np.uint8));Image.fromarray(b.astype(np.uint8)).resize((1024,480),0).save(R+'m.png')
