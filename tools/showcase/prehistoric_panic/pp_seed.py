import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np
from pp_read import W,C,OX
import pp_layout as L
import autotile as AT
T=[121 if (x,y) in L.g else 0 for y in range(L.H) for x in range(L.W)]
B=AT.shape(T,L.W,L.H,0)
inv={v+k:b for b,v in AT.BASE.items() for k in range(3)}
base=[inv.get(i,i) for i in B]
cells=[]
for y in range(L.H):
    for x in range(L.W):
        if (x,y) in L.g and base[y*L.W+x]==246:
            a=W[y*16:y*16+16,OX+x*16:OX+x*16+16];c=C[y*16:y*16+16,OX+x*16:OX+x*16+16]
            if a.shape[1]==16 and (c>=4).all():cells.append((x,y,a))
A=np.stack([a for *_,a in cells]).astype(float);med=np.median(A,0)
bright=((A-med).sum(3)>90).sum((1,2));dark=((med-A).sum(3)>90).sum((1,2))
kind=np.where(bright<12,0,np.where(dark>6,2,1));print(len(cells),np.bincount(kind))
def v(x,y,s):return AT.VAR[((y*3+max(s,0)+x)%100+100)%100]
best=[]
for s in range(100):
    for dy in range(1):
        vs=np.array([v(x,y,s) for x,y,_ in cells]);t=np.zeros((4,3),int);np.add.at(t,(vs,kind),1);best.append((t.max(1).sum()/len(cells),s,t.tolist()))
for b in sorted(best,reverse=True)[:4]:print(b)
print([(x,y,int(k)) for (x,y,_),k in zip(cells,kind) if k])
X=np.array([(x,y) for x,y,_ in cells]);r=[]
for m in (100,64,97,50,128,99,101,256):
    for a in range(1,14):
        for b in range(1,42):
            h=(X[:,0]*a+X[:,1]*b)%m;d={}
            for q,k in zip(h,kind):d.setdefault(int(q),[]).append(int(k))
            bad=sum(len(q)-max(q.count(0),q.count(1),q.count(2)) for q in d.values());n=sum(1 for q in d.values() if len(q)>1)
            r.append((bad-n*0.0,-n,m,a,b))
r.sort();print(r[:12])
