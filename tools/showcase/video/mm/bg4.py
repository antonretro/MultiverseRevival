import sys,numpy as np
from PIL import Image
from scipy import ndimage as nd
from scipy.cluster.vq import kmeans2
u=np.load('mm/bgf.npy').copy();H,W=240,512
z=np.load('mm/bg.npz');ok=z['d']>=50;ok[:14]=False;ok[206:]=False
for x0,x1 in((0,70),(184,236)):u[0:44,x0:x1]=np.median(u[46:58,x0:x1],0)
u[5:14,396:440]=np.array((6,10,23.));u[2:14,488:512]=np.array((6,10,23.))
C=np.array([(6,10,23),(20,17,44),(27.5,24,57),(18,18,41),(13,14,34),(11,12,31),(9,11,28),(3,4,14),(9,9,25),(15,14,37),(40,40,74),(60,58,100),(34,33,64)],float)
d=((u[:,:,None]-C[None,None])**2*np.array([2,2,1])).sum(3);k=d.argmin(2);far=np.sqrt(d.min(2));g=u.sum(2)
junk=(far>14)|((u[...,2]-u[...,0]>42))|(g<18)
# marks (X, leaves, twigs) stay: only where the bright rooms showed them
keep=ok&nd.binary_opening(~nd.binary_dilation(junk&~ok),np.ones((2,2)));junk&=~(ok&(far<40)&(u[...,2]-u[...,0]<46))
def mode(k,m,r=7):
    s=np.stack([nd.uniform_filter(((k==i)&m).astype(np.float32),r*2+1,mode='wrap') for i in range(3)]);return s.argmax(0)
ku=k.copy();md=mode(k,~junk)
ku[junk]=md[junk]
# below: no dots inside the flat clouds unless they belong to a mark
flat=np.isin(ku,(0,1,2));sp=~flat;lb,n=nd.label(sp,np.ones((3,3)));sz=nd.sum(sp,lb,range(1,n+1));small=np.isin(lb,1+np.nonzero(sz<5)[0]);ku[small]=mode(ku,flat)[small]
q=C[ku]
# leaves and X marks in their own colours from the bright rooms
mk=ok&(far>5)&(far<60)&~junk;q[mk]=u[mk]
np.save('mm/bgq.npy',q.astype(np.float32));Image.fromarray(np.clip(np.concatenate([q,q],1)[:,:640]*3,0,255).astype(np.uint8)).resize((1920,720),0).save('mm/bg.png')
