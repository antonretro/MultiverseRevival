import sys,numpy as np,pickle;sys.path.insert(0,'C:/mvr_video/work')
from PIL import Image
f,t,x,a,b,s,o=sys.argv[1:8];x=float(x);F=np.load(f,mmap_mode='r');z=np.load(t);W=[]
for i in range(int(a),int(b),int(s)):
    px,py=z['p'][i-int(z['a'])];u=int(x*16-24-px)
    if 0<=u<=416-48:W.append(np.asarray(F[i])[:,u:u+48])
W=W[:24];Image.fromarray(np.concatenate(W,1)).save(o);print(len(W))
