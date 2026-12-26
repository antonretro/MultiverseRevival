"""put every frame exactly on the tile grid, using the 16 px dot pattern of the two rocks as the ruler"""
import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np
TEX,LT=np.load('C:/mvr_video/work/pp/ref.npy')
F=np.load('C:/mvr_video/work/pp/f.npy',mmap_mode='r');P=np.load('C:/mvr_video/work/pp/pos.npy')
n=min(len(F),len(P));OX=28;rng=np.random.default_rng(1);Q=P.copy();sh=[]
for i in range(n):
    f=np.asarray(F[i])[30:,8:414].astype(np.float32);pts=[]
    for T in(TEX,LT):
        y,x=np.nonzero(np.abs(f-T.mean((0,1))).sum(2)<110)
        if len(y)>4000:k=rng.choice(len(y),4000,False);y,x=y[k],x[k]
        pts.append((T,y+30,x+8,f[y,x]))
    def score(a,b):return sum((np.abs(v-T[(y+P[i,1]+b)%16,(x+P[i,0]+a-OX)%16]).sum(1)<24).sum() for T,y,x,v in pts)-2*(abs(a)+abs(b))
    best=max((score(a,b),a,b) for a in range(-3,4) for b in range(-3,4));Q[i]=P[i]+best[1:];sh.append(best[1:])
from collections import Counter
print(Counter(sh).most_common(12));np.save('C:/mvr_video/work/pp/pos.npy',Q)
