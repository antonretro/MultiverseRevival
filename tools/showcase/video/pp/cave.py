"""cave.py: the backdrop of the dark rooms: only where the map says it is open air; the dim value counts (Mario's light makes it brighter)"""
import sys,numpy as np;sys.path.insert(0,'pp')
from cells import *
from PIL import Image
F=[np.load(f'pp/f{k}.npy',mmap_mode='r') for k in(0,1)]
def samples(ns,step=8):
    for n in ns:
        t=np.load(f'pp/m{n}.npz');w,h=SIZE[n];oy,ox=OFF[n];s=np.ones((h,w),bool)
        for x,y in GR[n]|RK.get(n,set())|SEMI.get(n,set())|{c for f in FRONT.get(n,()) for c in f}:
            if x<w and y<h:s[y,x]=False
        from scipy import ndimage as nd;s=nd.binary_erosion(np.kron(s,np.ones((16,16),bool)),np.ones((5,5)))
        for i,p in list(zip(t['i'].tolist(),t['p'].tolist()))[::step]:
            cx,cy=int(p[0]),int(p[1]);yy=np.clip(np.arange(240)+cy-oy,0,s.shape[0]-1);xx=np.clip(np.arange(416)+cx,0,s.shape[1]-1);k=s[np.ix_(yy,xx)].copy();k[8:62,290:408]=False;k[8:42,10:66]=False;k[8:42,190:228]=False
            a=F[i//1080][i%1080].astype(np.float32);k&=(a.max(2)<75)&(a[...,2]>a[...,0]*1.12);yield cx,cy,a,k
def build(ns,rx,ry,step=8,W=512,H=512):
    B=np.zeros((24,H,W),np.uint16)
    for cx,cy,a,k in samples(ns,step):
        y,x=np.nonzero(k);v=np.minimum(a[y,x].mean(1)/3.2,23).astype(int);np.add.at(B,(v,(y+round(cy*ry))%H,(x+round(cx*rx))%W),1)
    return B
def quant(B,q=.35):
    c=B.cumsum(0);n=c[-1];return np.where(n>0,(c<n*q).sum(0),-1),n
if __name__=='__main__':
    for ns in('AB','CD'):
        for rx in(.25,.33,.5,.67,.75):
            B=build(ns[0],rx,0,40);k,n=quant(B);m=B.sum(0);u=(B*np.arange(24)[:,None,None]).sum(0)/np.maximum(m,1);v=(B*(np.arange(24)[:,None,None]-u)**2).sum(0)/np.maximum(m,1);print(ns[0],rx,round(float(v[m>4].mean()),2),int((m>4).sum()))
