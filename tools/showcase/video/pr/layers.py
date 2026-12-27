"""the four far layers of Prehistoric Panic, clean, with see-through sky: L['A'],L['B'],L['C'],L['D']"""
import numpy as np,pickle
from PIL import Image
from scipy import ndimage as nd
near=lambda m,L,t:np.abs(m[...,None,:]-np.array(L,np.float32)).sum(-1).min(-1)<t
GR,SKY=np.array((3,151,18),np.float32),np.array((255,205,202),np.float32)
O=np.load('layA.npy');yy,xx=np.mgrid[0:401,0:512]
far=near(O,[(3,151,18),(26,92,0),(64,104,0),(0,108,60),(20,120,50),(48,170,60),(98,110,20),(150,140,20)],52);log=(xx>=413)&(xx<=433)&(yy>150)
bad=(yy>150)&(xx>270)&(xx<504)&~far&~(log&(yy<224));O[bad&~((xx>350)&(xx<500)&(yy<224))]=GR
q=bad&(xx>350)&(xx<500)&(yy<224);d,i=nd.distance_transform_edt(q,return_indices=True);O[q]=O[i[0],i[1]][q]
O[224:312,270:512]=np.where(near(O[224:312,270:512],[(48,170,60),(180,120,20),(130,80,10)],70)[...,None],O[224:312,270:512],GR)
T=O[164:224,340:505].copy();u=T[:,68:100];u[~near(u,[(26,92,0),(64,104,0)],40)]=(26,92,0);T[:,68:100]=u;T[near(T,[SKY],60)]=GR;O[224:284,340:505]=T[::-1]
O[300:350,318:360]=GR                                            # a rock that stood there
# single specks
for c in range(2):
    m=np.stack([nd.median_filter(O[...,k],5,mode='wrap') for k in range(3)],-1);z=np.abs(O-m).sum(2)>70;lb,n=nd.label(z,np.ones((3,3)));s=np.bincount(lb.ravel());w=z&(s[lb]<9);O[w]=m[w]
def alpha(o,sky,t=26):return np.dstack([o,np.where(np.abs(o-sky).sum(2)<t,0,255.)])
L={'A':alpha(O,SKY)}
B=np.roll(O,-158,1);B=np.concatenate([np.zeros((62,512,3),np.float32)+SKY,B])[:240].copy();B[:158]=SKY
b1=np.load('f2B1.npz');c=near(b1['m'],[(200,229,240),(176,212,232)],40)&(b1['n']>2);lb,n=nd.label(nd.binary_closing(c[:150],np.ones((5,5))));                    # the small clouds
for k,s in enumerate(nd.find_objects(lb),1):
    if (lb[s]==k).sum()>250:
        w=lb[s]==k;p=b1['m'][s].copy();p[~near(p,[(200,229,240),(176,212,232),(90,130,160)],110)]=(200,229,240);B[s][w]=p[w]
L['B']=alpha(B,SKY)
C=np.load('farC5.npz')['m'][:240].copy();C[:3]=SKY;mint=np.array((213,243,228),np.float32);w=near(C,[SKY,mint],60);C[~w]=np.where(yy[:240]>110,1,0)[...,None][~w]*mint+np.where(yy[:240]>110,0,1)[...,None][~w]*SKY;C[-3:]=C[-4];L['C']=alpha(C,SKY)
D=np.load('farD.npz')['m'][:240].copy();D[:4]=SKY;D[-3:]=D[-4];D=np.stack([nd.median_filter(D[...,k],3,mode='wrap') for k in range(3)],-1);sat=D.max(2)-D.min(2);w=(yy[:240]>195)&(sat>60);d,i=nd.distance_transform_edt(w,return_indices=True);D[w]=D[i[0],i[1]][w]
w=(yy[:240]<60)&~near(D,[SKY,(200,229,240),(176,212,232),(90,130,160)],60);D[w]=SKY;L['D']=alpha(D,SKY)
pickle.dump(L,open('layers.pkl','wb'))
if __name__=='__main__':
    W=Image.new('RGB',(1552,660),(255,120,255))
    for n,p in zip('ABCD',((0,0),(520,0),(520,250),(1040,0))):q=Image.fromarray(L[n].astype(np.uint8));W.paste(q,p,q)
    W.save('zz.png')
