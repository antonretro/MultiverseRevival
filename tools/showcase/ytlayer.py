"""ytlayer.py: how fast the sky behind the level moves, and the sky itself. sky(frame) says which pixels are sky."""
import sys,numpy as np
def ratio(F,P,ids,sky,axis,cand):
    """the speed (share of the camera's) at which the sky lines up best with itself"""
    best=[]
    for r in cand:
        S=np.zeros((900,1600,3),np.float32);N=np.zeros((900,1600),np.float32);Q=np.zeros((900,1600),np.float32)
        for i in ids:
            f=np.asarray(F[i]).astype(np.float32);k=sky(f);o=np.round(P[i]*(r if axis==2 else np.array([r,0]) if axis==0 else np.array([0,r]))).astype(int);y,x=o[1],o[0]
            S[y:y+240,x:x+416]+=f*k[...,None];Q[y:y+240,x:x+416]+=(f*f).sum(2)*k;N[y:y+240,x:x+416]+=k
        g=N>2;v=(Q[g]-(S[g]**2).sum(1)/N[g]);best.append((float(v.sum()/N[g].sum()),round(float(r),3),int(g.sum())))
    return sorted(best)[:4]
