import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np
import pp_layout as L
from scipy import ndimage as nd
F=np.load('C:/mvr_video/work/pp/f.npy',mmap_mode='r');P=np.load('C:/mvr_video/work/pp/pos.npy')
wall=np.load('C:/mvr_video/work/pp/wall.npy')
H,Wd=441,1319;fg=np.zeros((H,Wd),bool)
for (x,y) in L.g:fg[y*16:y*16+16,28+x*16:28+x*16+16]=1
h,w=wall.shape[:2];w=min(w,Wd-28);fg[:h,28:28+w]|=wall[:,:w,3]>0
for x,n,y in L.semi:fg[y*16:y*16+16,28+x*16:28+(x+n)*16]=1
for x,y in L.donut+L.flip+L.quest+L.coins+L.clock:fg[y*16:y*16+16,28+x*16:28+x*16+16]=1
fg[:, :28]=1;fg[23*16:]=1
fg=nd.binary_dilation(fg,iterations=2)
def hud(i):
    m=np.ones((240,426),bool);m[:26,10:66]=0;m[6:60,186:234]=0;m[:26,294:]=0;m[24:54,336:]=0;m[:,:8]=0;m[:,412:]=0
    if i<75 or 165<i<205:m[194:226,36:394]=0
    return m
I=[i for i in range(20,320) if i%2==0]
S=[]
for i in I:
    a=np.asarray(F[i]).astype(np.float32);x,y=P[i];m=np.zeros((240,426),bool);yy=slice(max(0,-y),min(240,H-y));xx=slice(max(0,-x),min(426,Wd-x))
    m[yy,xx]=~fg[max(0,y):y+240,max(0,x):x+426][:yy.stop-yy.start,:xx.stop-xx.start];m&=hud(i);S.append((a,m,x,y))
def score(rx,ry,cls,st=2):
    D={}
    ws=int(max(P[:,0])*rx)+430;hs=int(max(P[:,1])*ry)+244;s1=np.zeros((hs,ws));s2=s1.copy();n=s1.copy()
    for a,m,x,y in S[::st]:
        c=cls(a);ox,oy=int(round(x*rx)),int(round(y*ry));v=c*m;s1[oy:oy+240,ox:ox+426]+=v;s2[oy:oy+240,ox:ox+426]+=v*v;n[oy:oy+240,ox:ox+426]+=m
    k=n>3;var=(s2[k]/n[k]-(s1[k]/n[k])**2);return var.mean()
teal=lambda a:((np.abs(a-np.array([0,112,72])).sum(2)<70)*1.)
if __name__=='__main__':
    from PIL import Image
    r=[(score(rx,ry,teal,4),rx,ry) for rx in np.arange(0,1.01,.1) for ry in np.arange(0,1.01,.25)];r.sort();print([(round(float(a),5),round(float(b),2),round(float(c),2)) for a,b,c in r[:6]])
    _,bx,by=r[0];r=[(score(rx,ry,teal,3),rx,ry) for rx in bx+np.arange(-.08,.081,.02) for ry in by+np.arange(-.2,.21,.05) if 0<=ry<=1];r.sort();print([(round(float(a),5),round(float(b),3),round(float(c),3)) for a,b,c in r[:6]])
