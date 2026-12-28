"""the desert's backdrop: every frame of three areas votes for one of the hills' seven colours at each point (it scrolls at 0.35 of the ground)"""
import numpy as np
from scipy import ndimage as nd
from PIL import Image
Y='C:/mvr_video/yt/l3/';C=np.array([(226,221,184),(222,252,255),(160,210,240),(184,168,97),(150,133,45),(107,92,0),(82,72,0)],np.int32)
T=np.full((64,64,64),-1,np.int8);g=np.arange(64)*4+2;G=np.stack(np.meshgrid(g,g,g,indexing='ij'),-1);d=((G[...,None,:]-C)**2).sum(-1);T=np.where(d.min(-1)<700,d.argmin(-1),-1).astype(np.int8)
ref=np.load(Y+'s1.npz')['bg'].astype(np.int32)
def quant(f):f=f.astype(int)>>2;return T[f[...,0],f[...,1],f[...,2]]
def votes(n,base,step,R):
    """each frame finds its own place on the reference R (class picture 158x512), then votes"""
    z=np.load(Y+n+'.npz');V=np.zeros((7,176,512),np.int32);X=np.arange(416);F=[np.conj(np.fft.rfft((R==j).astype(np.float32),axis=1)) for j in(0,3,4,5,6)];log=[]
    for i,p in list(zip(z['i'],z['p']))[::step]:
        q,r=divmod(int(i),330);k=quant(np.asarray(np.load(Y+f'bb{q+base}.npy',mmap_mode='r')[r])[:176]);s=0
        for j,c in zip((0,3,4,5,6),F):
            m=np.zeros((158,512),np.float32);m[:,:416]=k[:158]==j;s=s+np.fft.irfft((np.conj(np.fft.rfft(m,axis=1))*np.conj(c)).sum(0),512)*(1 if j else .3)
        o=int(np.argmax(s));log.append((int(p[0]),o));c=(X+o)%512
        for j in range(7):np.add.at(V[j].T,c,(k==j).T)
    return V,log
if __name__=='__main__':
    R=quant(ref)[:158];V=0
    for n,b in(('mB_5',4),('mA_1',0),('mA_3',0)):v,l=votes(n,b,3,R);V=V+v;print(n,l[::12])
    R=V.argmax(0)[:158];V=0
    for n,b in(('mB_5',4),('mA_1',0),('mA_3',0)):v,l=votes(n,b,3,R);V=V+v
    k=V.argmax(0);k[V.sum(0)<2]=-1;q=nd.distance_transform_edt(k<0,return_indices=True)[1];k=k[q[0],q[1]]
    for it in range(2):
        for i in range(7):
            l,n=nd.label(k==i);z=nd.sum(k==i,l,range(1,n+1));k[np.isin(l,1+np.nonzero(z<9)[0])]=-1
        q=nd.distance_transform_edt(k<0,return_indices=True)[1];k=k[q[0],q[1]]
    v=np.stack([nd.uniform_filter((k==i).astype(np.float32),3,mode=('nearest','wrap')) for i in range(7)]);m=v.argmax(0);k=np.where(v.max(0)>.65,m,k)
    n=k[46:66,200:236].copy();n[~np.isin(n,(1,2))]=0
    for x,y in((26,40),(440,72)):k[y-11:y+9,x-18:x+18]=n              # one clean cloud for all three
    k[150:176,315:334]=np.where(k[150:176,315:334]==6,0,k[150:176,315:334]);k[165:176,388:396]=0
    o=C[k].astype(np.uint8);np.save(Y+'back.npy',o);Image.fromarray(o).resize((1536,528),0).save(Y+'back.png')
