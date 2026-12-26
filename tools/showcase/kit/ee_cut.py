import sys;sys.path.insert(0,'C:/mvr_video/work/kit')
from ee_bg import *
from scipy import ndimage as nd
n,mu,v=stitch(P2,.5,0,W=2048,step=5);n1,mu1,v1=stitch(P1,.5,0,W=2048,step=5)
W=512                                                       # measured: the hills repeat every 512 px
# where the second half's hills sit against the first half's
def fold(n,mu,W):
    N=np.zeros((240,W));M=np.zeros((240,W,3))
    for x in range(0,2048,W):
        q=n[:,x:x+W];N[:,:q.shape[1]]+=q;M[:,:q.shape[1]]+=mu[:,x:x+W]*q[...,None]
    return N,M/np.maximum(N,1)[...,None]
Na,Ma=fold(n1,mu1,W);Nb,Mb=fold(n,mu,W)
s=min(range(W),key=lambda s:np.abs(np.roll(Mb,s,1)-Ma).sum(2)[(Na>2)&(np.roll(Nb,s,1)>2)].mean());print('shift',s)
N=Na+np.roll(Nb,s,1);BG=(Ma*Na[...,None]+np.roll(Mb*Nb[...,None],s,1))/np.maximum(N,1)[...,None]
print('unseen',(N<2).mean())
# holes: from the nearest seen pixel above
if (N<2).any():
    ix=nd.distance_transform_edt(N<2,return_distances=False,return_indices=True);BG=BG[ix[0],ix[1]]
np.savez_compressed(R+'ee/bg.npz',bg=BG.astype(np.uint8),s=s,n=N)
Image.fromarray(np.concatenate([BG,BG],1).clip(0,255).astype(np.uint8)).save(R+'m.png')
def cut(P,off,w,ph,name):
    """how often each place of the stage differs from the hills behind it, and its usual colour when it does"""
    d=np.zeros((240,w));c=np.zeros((240,w));m=np.zeros((240,w,3))
    K=list(P);H=[[] for _ in range(1)]
    for i in K[::3]:
        X=P[i];a=np.asarray(F[i])[:,6:420].astype(np.int16);b=BG[:,(np.arange(6,420)+int(round(X*.5))+off)%W];q=np.abs(a-b).sum(2)>70;s_=np.ones(q.shape,bool);s_[:44,:112]=0;s_[:44,320:]=0;x=np.arange(6,420)+X;ok=x<w
        d[:,x[ok]]+=(q&s_)[:,ok];c[:,x[ok]]+=s_[:,ok];m[:,x[ok]]+=(a*(q&s_)[...,None])[:,ok]
    np.savez_compressed(R+name,f=(d/np.maximum(c,1)).astype(np.float32),c=c.astype(np.int16),m=(m/np.maximum(d,1)[...,None]).astype(np.uint8))
cut(*((P1,0,2048,0,'ee/cut1.npz') if sys.argv[1]=='1' else (P2,s,3264,0,'ee/cut2.npz')))
