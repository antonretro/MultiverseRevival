"""where the tall beams stand in area C, frame by frame: yellow columns between the two Amps"""
import numpy as np
F=np.load('f.npy',mmap_mode='r');z=np.load('pC.npz');o=[]
for k in range(0,len(z['i']),4):
    f=np.asarray(F[z['i'][k]]).astype(int);y=(f[...,0]>200)&(f[...,1]>190)&(f[...,2]<90);y[:50]=0;c=np.convolve(y.sum(0),np.ones(12),'same');L=[]
    for _ in range(3):
        x=int(c.argmax())
        if c[x]<190:break
        L.append(x);c[max(0,x-24):x+24]=0
    o.append((int(z['i'][k]),int(z['p'][k][0]),sorted(L),[int(z['p'][k][0]+x) for x in sorted(L)]))
for q in o:print(*q,end=' | ')
