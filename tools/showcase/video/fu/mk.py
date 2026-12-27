"""mk.py <A|B|C>: joins the tracks, stacks the area: 'm' the usual colour, 'hi' the brightest the wall itself gets (90th percentile), 'n' how often seen"""
import sys,numpy as np
from concurrent.futures import ThreadPoolExecutor
K=sys.argv[1];F=np.load('f.npy',mmap_mode='r');T=dict(A=['A0','A1','A2'],B=['B0','B1'],C=['C0','C1','C2'])[K];first=dict(A=70,B=838,C=1382)[K];pos={}
for t in T:
    z=np.load('t'+t+'.npz');p,a=z['p'],int(z['a']);o=np.zeros(2,int)
    if pos:o=pos[a+5]-p[5]
    for i in range(len(p)):
        if a+i>=first:pos.setdefault(a+i,p[i]+o)
ids=np.array(sorted(pos));P=np.array([pos[i] for i in ids]);P-=P.min(0)
if K=='C':
    r=np.load('fixC.npy').astype(float);k=np.arange(len(r))*2;good=r[:,1]>r[:,2]*1.25;s=(-P[k,0]-r[:,0])%16;good&=s<8
    s=np.array([np.median(s[max(0,i-9):i+10][good[max(0,i-9):i+10]]) if good[max(0,i-9):i+10].any() else np.nan for i in range(len(s))]);v=~np.isnan(s);P[:,0]+=np.round(np.interp(np.arange(len(P)),k[v],s[v])).astype(int)
np.savez(f'p{K}.npz',i=ids,p=P);W,H=P.max(0)+[416,240];print(K,W,H,len(ids))
M=np.ones((240,416),bool);M[8:26,8:72]=0;M[8:56,286:410]=0;M[8:44,188:232]=0
m=np.zeros((H,W,3),np.uint8);hi=m.copy();n=np.zeros((H,W),np.uint16)
def col(x0):
    x1=min(W,x0+48);I=[k for k in range(len(ids)) if P[k][0]<=x0 and P[k][0]+416>=x1]
    if not I:I=[k for k in range(len(ids)) if P[k][0]<x1 and P[k][0]+416>x0]
    if len(I)>150:I=I[::len(I)//150+1]
    S=np.zeros((len(I),H,x1-x0,3),np.float32);S[:]=np.nan
    for j,k in enumerate(I):
        u=x0-P[k][0];a,b=max(0,u),min(416,u+x1-x0);y=P[k][1];q=np.asarray(F[ids[k]][:,a:b]).astype(np.float32);q[~M[:,a:b]]=np.nan;S[j,y:y+240,a-u:b-u]=q
    c=(~np.isnan(S[...,0])).sum(0);g=S.sum(3);o=np.argsort(np.where(np.isnan(g),1e9,g),0)
    def pick(f):
        r=np.minimum((c*f).astype(int),np.maximum(c-1,0));k=np.take_along_axis(o,r[None],0)[0];yy,xx=np.mgrid[:H,:x1-x0];return np.nan_to_num(S[k,yy,xx])
    m[:,x0:x1]=pick(.5);hi[:,x0:x1]=pick(.9);n[:,x0:x1]=c
with ThreadPoolExecutor(3) as e:list(e.map(col,range(0,W,48)))
np.savez_compressed(f'm{K}.npz',m=m,hi=hi,n=n)
