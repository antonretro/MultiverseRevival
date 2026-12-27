"""area B (all black shapes): beams on/off, lifts up and down, white blocks that ever stood there"""
import numpy as np
from beamt import runs
F=np.load('f.npy',mmap_mode='r');z=np.load('pB.npz');P={int(i):int(x) for i,x in zip(z['i'],z['p'][:,0])}
K={i:(np.asarray(F[i]).max(2)<22) for i in P}
BE=[(12,4),(12,11),(22,6),(22,9),(52,14),(57,14),(62,14),(72,11),(77,11),(82,11)]+[(x,8) for x in(92,97,102,107,112,122,126,130,134,138,142,146,150)]
for x,y in BE:
    s=[]
    for i,cx in P.items():
        u=x*16-cx
        if 0<=u<=352:
            k=K[i][y*16:y*16+16,u+10:u+54];mid=k[7:9].mean();al=k.mean();s.append((i,'.' if al<.12 else '#' if mid>.75 else 'w'))
    print('B',x,y,runs(s))
for x in(14,34,44,54,59,64,74,79,84):
    s=[]
    for i,cx in P.items():
        u=x*16-cx
        if 24<=u<=392:
            k=K[i][60:236,u-22:u+22];k=np.concatenate([k[:,:12],k[:,-12:]],1).mean(1);r=np.convolve(k[:],[1,1,1],'same')
            s.append((i,int(60+np.argmax(r)) if r.max()>2.6 else 0))
    print('lift',x,[v for _,v in s][::3])
W={}
for i,cx in P.items():
    for y in(4,6,9,11,13):
        k=K[i][y*16:y*16+16]
        for t in range(-(-cx//16),(cx+400)//16):
            u=t*16-cx;q=k[:,u:u+16];W.setdefault((t,y),[]).append(q[3:13,2:14].mean()>.8 and q[:, :].mean()<.985 and not q[0,0])
print('blocks',{y:[t for (t,yy),v in sorted(W.items()) if yy==y and np.mean(v)>.12] for y in(4,6,9,11,13)})
