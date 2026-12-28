"""bgratio.py <map.npz> <frames,..>: scroll speed of the far layer (share of the ground's), by how sharp the frames stack at each speed"""
import sys,numpy as np
sys.path.insert(0,'C:/mvr_2/tools/showcase/video')
from trk import frames
z=np.load(sys.argv[1]);P,I=z['p'],z['i'];F=frames(sys.argv[2].split(','));L=np.cumsum([0]+[len(f) for f in F])
get=lambda i:np.asarray(F[np.searchsorted(L,i,'right')-1][i-L[np.searchsorted(L,i,'right')-1]]).astype(np.float32)
k=np.linspace(0,len(I)-1,60).astype(int);A=np.stack([get(I[j])[28:150].sum(2)/3 for j in k]);X=P[k,0]
def score(r,per):
    """median absolute spread of what lands on each background pixel"""
    W=per;S=np.full((len(k),122,W),np.nan,np.float32)
    for t in range(len(k)):S[t][:,(np.arange(416)+int(round(X[t]*r)))%W]=A[t][:, :] if W>=416 else A[t][:,:W]
    c=(~np.isnan(S)).sum(0);m=np.nanmedian(S,0);d=np.nanmedian(np.abs(S-m),0);return float((d[c>8]<6).mean())
import warnings;warnings.simplefilter('ignore')
R=[(score(r,512),r) for r in np.arange(0,1.001,.0625)];R.sort(reverse=True);print('coarse',[(round(s,3),round(r,4)) for s,r in R[:5]])
b=R[0][1];Q=[(score(r,512),r) for r in np.arange(b-.06,b+.061,.01)];Q.sort(reverse=True);print('fine',[(round(s,3),round(r,3)) for s,r in Q[:5]])
