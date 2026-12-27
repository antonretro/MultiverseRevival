import numpy as np
from PIL import Image
from scipy import ndimage as nd
z1,z2,z0=np.load('f2A1.npz'),np.load('f2A2.npz'),np.load('farA.npz')
G=np.array([(114,78,42),(150,110,78),(170,130,100),(192,150,120),(0,165,0),(0,204,0),(0,192,0),(0,132,0),(72,42,18),(255,255,255),(210,170,140),(148,108,82),(136,100,66),(8,4,0),(255,230,60),(220,150,30),(240,120,100)],np.float32)
ok=lambda m:np.abs(m[:,:,None]-G).sum(3).min(2)>26
def near(m,L,t):return np.abs(m[:,:,None]-np.array(L,np.float32)).sum(3).min(2)<t
O=np.zeros((401,512,3),np.float32);K=np.zeros((401,512),bool)
for m,k in((z1['m'],z1['n']>2),(z2['m'],z2['n']>2),(z0['m'],z0['v']>.45)):
    k=k&ok(m)&~K;O[k]=m[k];K|=k
O[312:]=np.where(near(O[312:],[(3,151,18),(20,160,40),(40,165,60)],60)[...,None]&K[312:,:,None],O[312:],(3,151,18));K[312:]=1        # below: plain leaves
# specks that are neither: median vote of the known ones around
for r in(1,2,3,5,8,12):
    for _ in range(3):
        if K.all():break
        w=nd.uniform_filter(K.astype(np.float32),2*r+1);d,i=nd.distance_transform_edt(~K,return_indices=True);q=(~K)&(d<=r)&(w>.3);O[q]=O[i[0][q],i[1][q]];K|=q
d,i=nd.distance_transform_edt(~K,return_indices=True);O=O[i[0],i[1]]
O[:110]=np.where(near(O[:110],[(200,229,240),(150,200,215)],60)[...,None]&(np.arange(110)[:,None,None]>90),O[:110],(255,205,202))
np.save('layA.npy',O);Image.fromarray(np.concatenate([O,O],1).astype(np.uint8)).resize((1536,602),0).save('zz.png')
