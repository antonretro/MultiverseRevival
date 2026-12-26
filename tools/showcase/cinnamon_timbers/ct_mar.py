import numpy as np,ct_layout as L
from PIL import Image
F=np.load('ct10.npy',mmap_mode='r');P=np.load('ct10_pos.npy').round().astype(int)
cols=[x for a,b in L.marimba for x in range(a,b+1)];im=Image.new('RGB',(1500,16*4*5));out={}
for k in range(4):
    S=[]
    for x in cols:
        if x%4!=k:continue
        for i in range(0,len(F),1):
            X=x*16-P[i,0]-1;Y=208-P[i,1]
            if 0<=X<=F.shape[2]-16 and 0<=Y<=F.shape[1]-16:
                a=np.asarray(F[i,Y:Y+16,X:X+16]).astype(float);S.append((x,i,a))
    A=np.stack([s[2] for s in S]);bd=np.r_[A[:,1:3].reshape(len(A),-1).T].T;med=np.median(bd,0);ok=np.abs(bd-med).mean(1)<30
    A=A[ok];I=[S[j][1] for j in np.where(ok)[0]];sharp=np.abs(np.diff(A.sum(3),axis=2)).mean((1,2));q=sharp>=np.quantile(sharp,.6);A=A[q];I=[i for i,t in zip(I,q) if t]
    # group equal pictures
    G=[]
    for a in A:
        for g in G:
            if np.abs(a-g[0]).mean()<15:g[1]+=1;g[2].append(a);break
        else:G.append([a,1,[a]])
    G.sort(key=lambda g:-g[1]);print(k,len(A),[g[1] for g in G[:8]])
    for j,g in enumerate(G[:18]):im.paste(Image.fromarray(np.median(g[2],0).astype(np.uint8)).resize((80,80),0),(j*82,k*80))
    out[k]=[(g[1],np.median(g[2],0)) for g in G[:8]]
import pickle;pickle.dump(out,open('mar.pkl','wb'));im.save('m.png')
