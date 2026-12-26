"""the plant: median of aligned frames, then a stalk of swaying balls"""
import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np,pickle,warnings
from PIL import Image
from pp_cut import cut,GR
from pp_fix import fix
DX=[]
warnings.simplefilter('ignore')
A=np.load('C:/mvr_video/work/pp/g_p2.npy').astype(float)
def head(I,ref):
    X0,Y0=776-653,300-160;t=None;S=[]
    base=A[ref];ys,xs=np.nonzero((base[...,0]>150)&(base[...,1]<90)&(base[...,2]>150)&(np.arange(426)[None]<172)&(np.arange(426)[None]>120));cy=ys.max();T=base[cy-34:cy+9,X0:X0+44]
    for i in I:
        best=min((np.quantile(np.abs(A[i][cy+dy-34:cy+dy+9,X0+dx:X0+dx+44]-T).sum(2)[10:30,2:36],.6),dx,dy) for dy in range(-12,26) for dx in range(-6,7));e,dx,dy=best;DX.append((i,dx,dy))
        c=A[i][cy+dy-34:cy+dy+9,X0+dx:X0+dx+44].copy();yy=np.arange(cy+dy-34,cy+dy+9)
        if e<75:c[yy>=192-1]=np.nan;S.append(c)
    print('frames used',I,'->',end=' ');print('n',len(S));m=np.nanmedian(np.stack(S),0);return np.nan_to_num(m,nan=0)
def seg():
    F=np.load('C:/mvr_video/work/pp/f.npy',mmap_mode='r');P=np.load('C:/mvr_video/work/pp/pos.npy');I=range(257,266)
    return np.median(np.stack([np.asarray(F[i])[268-P[i,1]:292-P[i,1],1020-P[i,0]:1052-P[i,0]] for i in I]),0)
if __name__=='__main__':
    op=head([4,5,12,13],5);late=head([27,28,29],5);op[:27]=np.where((np.abs(late[:27]-op[:27]).sum(2)>40)[...,None],late[:27],op[:27]);cl=head([0,1,7,8,15,16,17,23,24,25,31],8);sg=seg()
    print(sorted(DX));k=dict(ref=[GR],d=44,sides='tlr');H={n:cut(a,**k)[0] for n,a in(('open',op),('closed',cl))};sg_,_=cut(sg,T=135,sides='lr')
    pickle.dump(dict(H=H,seg=sg_,raw=sg),open('C:/mvr_video/work/pp/plant.pkl','wb'))
    o=Image.new('RGB',(1300,480),(200,60,200));x=0
    for q in(np.dstack([late,op[...,0]*0+255]),np.dstack([op,op[...,0]*0+255]),H['open'],H['closed'],np.dstack([sg,sg[...,0]*0+255]),sg_):
        q=q.copy();q[...,:3]=fix(q[...,:3]);i=Image.fromarray(q.round().astype(np.uint8),'RGBA').resize((q.shape[1]*8,q.shape[0]*8),0);o.paste(i,(x,0),i);x+=i.size[0]+10
    o.save('C:/mvr_video/work/m.png')
