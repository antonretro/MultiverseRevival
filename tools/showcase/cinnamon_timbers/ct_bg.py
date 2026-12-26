import numpy as np
from PIL import Image
from ct_sky import *
U=[i for i in use if P[i,1]==0]
def fold(r,shift=0):
    hist=np.zeros((240,512,4096),np.uint16);q=lambda f:(f[...,0]>>4).astype(int)*256+(f[...,1]>>4)*16+(f[...,2]>>4)
    fr=[];FB=free.copy();T=sorted(free2,key=lambda t:t[3])
    for i in U:
        while T and i>T[0][3]:
            x0,y0,mm,_=T.pop(0);FB[y0:y0+mm.shape[0],x0:x0+mm.shape[1]]|=mm
        f=np.asarray(F[i][:240,4:420]);m=FB[:240][:,np.clip(cols+P[i,0],0,L.W*16-1)].copy()
        m[:36,:66]=0;m[:36,286:]=0;m[:40,180:232]=0
        if i<45 or 75<i<150:m[186:224]=0
        X=(np.arange(416)+4+int(np.floor(P[i,0]*r+.5)))%512;fr.append((f,m,X))
    Y=np.arange(240)[:,None]
    for f,m,X in fr:
        c=q(f);yy,xx=np.where(m);np.add.at(hist,(yy,X[xx],c[yy,xx]),1)
    md=hist.argmax(2);t=hist.sum(2);c=hist.max(2)/np.maximum(t,1);acc=np.zeros((240,512,3));n=np.zeros((240,512))
    for f,m,X in fr:
        ok=m&(q(f)==md[:,X]);yy,xx=np.where(ok);np.add.at(acc,(yy,X[xx]),f[yy,xx]);np.add.at(n,(yy,X[xx]),1)
    return acc/np.maximum(n,1)[...,None],t,c
if __name__=='__main__':
    o=[]
    for n,r in (('A',0),('B',.33),('C',.66)):
        im,t,c=fold(r);np.savez(f'bg_{n}.npz',im=im,t=t,c=c);v=im.copy();v[t<3]=(255,0,255);o.append(v);print(n,'seen',round(float((t>2).mean()),3))
    Image.fromarray(np.clip(np.vstack(o),0,255).astype(np.uint8)).resize((1024,1440),0).save('bg.png')
