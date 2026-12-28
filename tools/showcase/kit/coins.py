"""coins.py <map.npz> <base> [drift x:phi,...]: cells that show a coin in a good share of the frames before Mario gets there"""
import sys,numpy as np
z=np.load(sys.argv[1]);P,I=z['p'],z['i'];base=int(sys.argv[2]);K=[tuple(map(float,q.split(':'))) for q in sys.argv[3].split(',')];phi=lambda x:np.interp(x,[k[0] for k in K],[k[1] for k in K]);H=z['m'].shape[0];W=int(P[:,0].max())+416;S=np.zeros((H,W),np.uint16);N=S.copy();F={}
for i,(x,y) in list(zip(I,P))[::2]:
    q,r=divmod(int(i),330);q+=base
    if q not in F:F[q]=np.load(f'bb{q}.npy',mmap_mode='r')
    f=np.asarray(F[q][r]).astype(int);g=(f[...,0]>225)&(f[...,1]>205)&(f[...,2]<110)&(f[...,1]-f[...,2]>110);S[y:y+240,x:x+416]+=g;N[y:y+240,x:x+416]+=1
R=(S/np.maximum(N,1))>.13;out=[]
for c in range(W//16):
    for r in range(H//16):
        x=int(round(c*16+phi(c*16)));q=R[r*16:r*16+16,x:x+16]
        if q.shape[1]==16 and 12<q.sum()<150:out.append((c,r,int(q.sum())))
print(sys.argv[1],[(c,r) for c,r,n in out])
