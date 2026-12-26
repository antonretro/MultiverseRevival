import numpy as np
from PIL import Image
from ct_sky import *
def stitch(r,y0,y1,U=None):
    U=U or use;w=420+int(P[U,0].max()*r)+8;h=y1-y0;off=np.round(P[U,0]*r).astype(int)
    S=[[] for _ in range(1)];cnt=np.zeros((h,w),np.int32);acc=np.zeros((h,w,3),np.float32)
    hist=np.zeros((h,w,512),np.uint16)
    A=[]
    for k,i in enumerate(U):
        yy=np.arange(y0,y1);fr=np.asarray(F[i][y0:y1,4:420]);m=free[np.clip(yy+P[i,1],0,239)][:,np.clip(cols+P[i,0],0,L.W*16-1)]
        code=(fr[...,0]>>5).astype(int)*64+(fr[...,1]>>5)*8+(fr[...,2]>>5);Y,X=np.where(m);np.add.at(hist,(Y,X+off[k],code[Y,X]),1);A.append((fr,m,off[k]))
    md=hist.argmax(2);tot=hist.sum(2);conf=hist.max(2)/np.maximum(tot,1)
    for fr,m,o in A:
        code=(fr[...,0]>>5).astype(int)*64+(fr[...,1]>>5)*8+(fr[...,2]>>5);ok=m&(code==md[:,o:o+416]);acc[:,o:o+416]+=fr*ok[...,None];cnt[:,o:o+416]+=ok
    return acc/np.maximum(cnt,1)[...,None],tot,conf
def per(im,tot,conf,y):
    g=im[y].sum(2);ok=(tot[y]>3)&(conf[y]>.45);b=[]
    for p in range(48,min(700,g.shape[1]-60)):
        m=ok[:,p:]&ok[:,:-p]
        if m.sum()>800:b.append((round(float(np.abs(g[:,p:]-g[:,:-p])[m].mean()),1),p))
    b.sort();return b[:6]
if __name__=='__main__':
    out=[]
    for n,r,y0,y1 in (('A0',0,16,232),('B33',1/3,16,232),('C66',2/3,16,232)):
        im,t,c=stitch(r,y0,y1);np.savez(f'lay_{n}.npz',im=im,t=t,c=c);v=im.copy();v[(t<2)]=(255,0,255);out.append(v[:,:1980]);print(n,im.shape)
        if r:print(per(im,t,c,slice(90,118) if n=='B33' else slice(116,160)))
    H=sum(v.shape[0]+4 for v in out);o=np.zeros((H,1980,3),np.uint8);y=0
    for v in out:o[y:y+v.shape[0],:v.shape[1]]=np.clip(v,0,255);y+=v.shape[0]+4
    Image.fromarray(o).save('lay.png')
