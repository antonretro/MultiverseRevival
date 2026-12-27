"""how far the forest moves for each camera step: pairs of frames, sky pixels only"""
import sys,numpy as np;sys.path.insert(0,'mm')
from sheet import get
def norm(i):
    a=get(int(i)).astype(np.float32);b=a[...,2]+1;s=a.sum(2);m=(b/(a[...,1]+1)>1.5)&(a[...,0]/b<.72)&(b<100)&(a[...,2]>8);m[:58]=0;m[222:]=0;l=np.log(s+6)
    from scipy import ndimage as nd
    w=nd.gaussian_filter(m*1.,9)+1e-3;l=np.where(m,l-nd.gaussian_filter(np.where(m,l,0),9)/w,0);return np.clip(l,-.6,.6),m
def best(i,j,R,V=(0,)):
    (a,ma),(b,mb)=norm(i),norm(j);o=[]
    for v in V:
        B,MB=(np.roll(b,v,0),np.roll(mb,v,0))
        for d in R:
            if d>=0:x,mx,y,my=a[:,d:],ma[:,d:],B[:,:416-d],MB[:,:416-d]
            else:x,mx,y,my=a[:,:d],ma[:,:d],B[:,-d:],MB[:,-d:]
            k=mx&my;n=k.sum()
            if n<4000:continue
            u,w=x[k],y[k];o.append((float((u*w).sum()/np.sqrt((u*u).sum()*(w*w).sum())),d,v,int(n)))
    return sorted(o,reverse=True)[:3]
if __name__=='__main__':
    E=np.load('mm/mE.npz')['i'];Rr=np.load('mm/mR.npz')['i'];print('E~R',best(E[40],Rr[40],range(-300,301)))
    for n in 'AB':
        z=np.load(f'mm/m{n}.npz');I,P=z['i'],z['p'];x=P[:,0]
        for t in range(60,len(I)-120,len(I)//7):
            for w in(24,48,96):
                j=int(np.argmin(np.abs(x-(x[t]+w))));print(n,int(x[t]),int(x[j]-x[t]),[(round(c,2),d) for c,d,v,m in best(I[t],I[j],range(-4,130))])
