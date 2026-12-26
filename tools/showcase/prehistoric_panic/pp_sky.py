import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
from pp_bgfit import *
from pp_bgcomp import comp
from PIL import Image
isblue=lambda a:((np.abs(a-np.array([184,216,226])).sum(2)<60)|(np.abs(a-np.array([165,200,232])).sum(2)<50))
ispink=lambda a:(np.abs(a-np.array([238,190,186])).sum(2)<45)
sky=lambda a:nd.binary_erosion(isblue(a)|ispink(a),iterations=1)
def sc(rx,ry):
    ws=int(max(P[:,0])*rx)+430;hs=int(max(P[:,1])*ry)+244;s=np.zeros((hs,ws));n=s.copy()
    for a,m,x,y in Z:
        ox,oy=int(round(x*rx)),int(round(y*ry));s[oy:oy+240,ox:ox+426]+=a;n[oy:oy+240,ox:ox+426]+=m
    k=n>3;p=s[k]/n[k];return (p*(1-p)*n[k]).sum()/n[k].sum()
Z=[]
for a,m,x,y in S:
    k=m&sky(a)
    if k.sum()>800:Z.append(((isblue(a)&k)*1.,k,x,y))
print(len(Z),'frames with sky')
r=sorted((sc(a,b),a,b) for a in np.arange(0,1.01,.05) for b in np.arange(0,1.01,.25));print([tuple(round(float(q),4) for q in t) for t in r[:6]])
_,a0,b0=r[0];r=sorted((sc(a,b),a,b) for a in a0+np.arange(-.04,.041,.01) for b in np.clip(b0+np.arange(-.2,.21,.05),0,1));print([tuple(round(float(q),4) for q in t) for t in r[:5]])
_,a0,b0=r[0];o,c,s=comp(a0,b0,keep=sky);np.savez('C:/mvr_video/work/pp/bg_s.npz',o=o,c=c,r=(a0,b0));Image.fromarray(o.astype(np.uint8)).resize((o.shape[1]*2,o.shape[0]*2),0).save('C:/mvr_video/work/m.png');print(o.shape)
