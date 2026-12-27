"""stk.py <frames,..> <track.npz> <out prefix> name:first:last ...: joins each area's frames into one map: m median, hi 88% brightest, n times seen"""
import sys,numpy as np
from concurrent.futures import ProcessPoolExecutor
from trk import frames
from PIL import Image
def col(q):
    names,I,P,x0,x1,H=q;F=frames(names);L=np.cumsum([0]+[len(f) for f in F]);k=[j for j in range(len(I)) if P[j][0]<x1 and P[j][0]+416>x0]
    full=[j for j in k if P[j][0]<=x0 and P[j][0]+416>=x1];k=full if len(full)>12 else k
    if len(k)>110:k=[k[int(t)] for t in np.linspace(0,len(k)-1,110)]
    M=np.ones((240,416),bool);M[8:36,8:64]=0;M[8:56,290:410]=0;M[8:42,190:228]=0;S=np.full((len(k),H,x1-x0,3),np.nan,np.float32)
    for t,j in enumerate(k):
        i=I[j];f=np.searchsorted(L,i,'right')-1;u=x0-P[j][0];a,b=max(0,u),min(416,u+x1-x0);y=P[j][1];z=np.asarray(F[f][i-L[f]][:,a:b]).astype(np.float32);z[~M[:,a:b]]=np.nan;S[t,y:y+240,a-u:b-u]=z
    c=(~np.isnan(S[...,0])).sum(0);g=S.sum(3);o=np.argsort(np.where(np.isnan(g),1e9,g),0);yy,xx=np.mgrid[:H,:x1-x0]
    pick=lambda f:np.nan_to_num(S[np.take_along_axis(o,np.minimum((c*f).astype(int),np.maximum(c-1,0))[None],0)[0],yy,xx]).astype(np.uint8)
    return x0,pick(.5),pick(.88),np.minimum(c,65535).astype(np.uint16)
if __name__=='__main__':
    names=sys.argv[1].split(',');o=np.load(sys.argv[2])['o'];pre=sys.argv[3];FIX=pre.replace('/m','/e')+'%s.npz'
    with ProcessPoolExecutor(4) as ex:
        for s in sys.argv[4:]:
            n,a,b=s.split(':');a,b=int(a),int(b);k=(o[:,0]>a)&(o[:,0]<=b);d=o[k];I=[a]+d[:,0].astype(int).tolist();P=np.vstack([[0,0],np.cumsum(d[:,1:3],0)]).astype(int);P-=P.min(0)
            if len(FIX) and __import__('os').path.exists(FIX%n):
                e=np.load(FIX%n)['e'];u=np.zeros((len(P),2),int);c0=np.zeros(2)
                for t in range(len(P)):
                    if e[t,2]>.55:c0=c0+((e[t,:2]-c0+8)%16-8)
                    u[t]=c0
                P=P+u;P-=P.min(0)//16*16
            W,H=P.max(0)+[416,240]
            m=np.zeros((H,W,3),np.uint8);hi=m.copy();c=np.zeros((H,W),np.uint16)
            for x0,q,r,t in ex.map(col,[(names,I,P,x,min(W,x+48),H) for x in range(0,W,48)]):x1=x0+q.shape[1];m[:,x0:x1]=q;hi[:,x0:x1]=r;c[:,x0:x1]=t
            np.savez(pre+n+'.npz',m=m,hi=hi,n=c,p=P,i=np.array(I));Image.fromarray(np.clip(hi.astype(int)*1.5,0,255).astype(np.uint8)).save(pre+n+'.png');print(n,W,H,'path',P[0],P[-1],'unseen %.1f%%'%(100*(c==0).mean()))
