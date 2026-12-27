import numpy as np
from concurrent.futures import ThreadPoolExecutor
from tl import *
T=np.stack(sheet);F=np.load('f.npy',mmap_mode='r');z=np.load('pC.npz');I,P=z['i'],z['p'].copy()
def one(k):
    f=np.asarray(F[I[k]]).astype(np.float32);r=[]
    for ox in range(16):
        c=cells(f,ox,0)[4:] if P[k][1]>=4 else cells(f,ox,4-P[k][1])[4:];i,g,e=fit(c,T);r.append(int((e<.3).sum()))
    o=int(np.argmax(r));return o,r[o],sorted(r)[-2]
with ThreadPoolExecutor(3) as ex:R=list(ex.map(one,range(0,len(I),2)))
print([(int(I[2*n]),int((-P[2*n][0]-o)%16),b,c) for n,(o,b,c) in enumerate(R)][::6])
np.save('fixC.npy',np.array(R))
