"""cut.py: the author's own sheet (bonus room) without the mountains behind it -> pp/pieces.pkl; the mountains -> pp/bg.npy"""
import numpy as np,pickle
from PIL import Image
F=[np.load(f'pp/f{k}.npy',mmap_mode='r') for k in(0,1)];g=lambda a,b,s=1:np.stack([F[i//1080][i%1080] for i in range(a,b,s)]).astype(np.float32)
R=np.median(g(1945,2012,3),0);t=np.load('pp/mE.npz');P=dict(zip(t['i'].tolist(),t['p'][:,0].tolist()));cam=[P[i] for i in sorted(P)]
I0=[i for i in P if P[i]==0];E0=np.median(np.stack([F[1][i-1080] for i in I0[::2]]).astype(np.float32),0);I9=[i for i in P if P[i]==max(cam)];E9=np.median(np.stack([F[1][i-1080] for i in I9[::2]]).astype(np.float32),0);print(len(I0),len(I9),max(cam))
def shift(a,b,box,rng):
    y0,y1,x0,x1=box;o=[]
    for s in rng:
        c=np.roll(b,-s,1)[y0:y1,x0:x1];d=np.abs(a[y0:y1,x0:x1]-c).sum(2);o.append((np.median(d)+(d>60).mean()*100,s))
    return sorted(o)[:3]
print('R against E0',shift(R,E0,(110,195,300,410),range(-300,300)),'E9 against E0',shift(E9,E0,(80,130,230,330),range(-10,80)))
Image.fromarray(np.vstack([R,E0,E9]).astype(np.uint8)).save('pp/reb.png');np.savez('pp/reb.npz',R=R,E0=E0,E9=E9)
