import numpy as np
D='C:/mvr_video/work/cc/'
def join(L):
    P={};off=np.zeros(2,int)
    for n,a in L:
        h=np.load(D+n+'.npy')
        if P:d=np.array([P[a+j]-h[j] for j in range(6) if a+j in P]);assert (np.ptp(d,0)<=1).all(),(n,d.tolist());off=np.median(d,0).astype(int)
        for j,p in enumerate(h):P.setdefault(a+j,p+off)
    i=np.array(sorted(P));x=np.array([P[q] for q in i]);return i,x-x.min(0)
for n,L in(('A',[('h1',16),('h2',110),('h3',206),('h4',304)]),('B',[('h5',413)]),('D',[('d1',556),('d2',655),('d3',745)])):
    i,x=join(L);np.savez(D+n+'pos.npz',i=i,x=x);print(n,'size',x.max(0)+[426,240])
