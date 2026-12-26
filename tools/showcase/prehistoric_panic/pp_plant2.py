import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np,pickle
from PIL import Image
from scipy import ndimage as nd
from pp_cut import cut,GR
from pp_fix import fix
import contextlib,io
with contextlib.redirect_stdout(io.StringIO()):
    import pp_plant as Q
    op=Q.head([4,5,12,13],5);late=Q.head([27,28,29],5);op[:27]=np.where((np.abs(late[:27]-op[:27]).sum(2)>40)[...,None],late[:27],op[:27]);cl=Q.head([0,1,7,8,15,16,17,23,24,25,31],8);sg=Q.seg()
F=np.load('C:/mvr_video/work/pp/f.npy',mmap_mode='r');P=np.load('C:/mvr_video/work/pp/pos.npy')
Z=np.median(np.stack([np.asarray(F[i])[230-P[i,1]:300-P[i,1],1006-P[i,0]:1066-P[i,0]] for i in range(257,266)]),0)          # the frozen moment
T=op[2:32,0:33];e,zy,zx=min((np.quantile(np.abs(Z[y:y+30,x:x+33]-T).sum(2)[6:26],.6),y,x) for y in range(0,40) for x in range(0,27))
def flood(a,stop,sides):
    lab,n=nd.label(~stop);ids=set()
    for q in sides:ids|=set(lab[{'t':np.s_[0,:],'b':np.s_[-1,:],'l':np.s_[:,0],'r':np.s_[:,-1]}[q]])
    return ~np.isin(lab,list(ids-{0}))
mag=lambda a:((a[...,0]>a[...,1]+45)&(a[...,2]>a[...,1]+25))|(a.min(2)>150)
def hd(a):
    a=a[2:,0:33];z=Z[zy:zy+37,zx:zx+33];R=26                 # rows above R: this head, below: the frozen one
    ref=np.abs(a-np.array(GR)).sum(2)>46;m=np.zeros((37,33),bool);up=ref[:R].copy();m[:R]=flood(a[:R],up,'tlr')
    d=(z.sum(2)<150)|mag(z);low=flood(z[R-3:],d[R-3:],'lrb');m[R:]=low[3:]
    ol=(np.abs(z-np.array([72,108,8])).sum(2)<70)|((z.sum(2)<150)&(z[...,0]>z[...,1]));m[R:]&=~ol[R:];m[R:,0]=False;m[10:R,0:1]=False;m[12:20,0:3]&=~((a[12:20,0:3,1]>a[12:20,0:3,2]+30)&(a[12:20,0:3].sum(2)>110));lb,k=nd.label(m,np.ones((3,3)));sz=nd.sum(m,lb,range(1,k+1));m=lb==1+int(np.argmax(sz));m[12:20,0:2]&=a[12:20,0:2].sum(2)>330;m=nd.binary_fill_holes(m)&~((np.arange(37)[:,None]<R)&(ref==0) if 0 else np.zeros((37,33),bool));m&=nd.convolve(m.astype(int),np.ones((3,3)),mode='constant')>3
    c=np.zeros((37,33,4));c[:R,:,:3]=a[:R];c[R:,:,:3]=z[R:];c[...,3]=m*255;return c
O,C=hd(op),hd(cl)
b0=Z[46:58,1020-1006+5:1020-1006+23];ob=np.median(Z[48:56,17:19].reshape(-1,3),0);_k=flood(b0,np.abs(b0-ob).sum(2)>48,'lrtb');_l,_n=nd.label(_k);_k=_l==1+int(np.argmax(nd.sum(_k,_l,range(1,_n+1))));S=np.dstack([b0,_k*255.])
SP=12
def plant(k,n=8,balls=5):
    """picture k of n: mouth alternates, the sway runs down the stalk"""
    H=37+SP*balls;Wd=43;o=np.zeros((H,Wd,4))
    def put(p,x,y):
        h,w=p.shape[:2];q=o[y:y+h,x:x+w];m=p[...,3]>127;q[m]=p[m]
    sw=lambda i:int(round(3*np.sin(2*np.pi*(k/n-i/9))))
    for i in range(balls,0,-1):put(S,(Wd-18)//2+sw(i),35+SP*(i-1))
    put((O,C)[k%2],5+sw(0),0);return o
if __name__=='__main__':
    print('match',e,zy,zx,S.shape);im=Image.fromarray(S.round().astype(np.uint8),'RGBA').resize((S.shape[1]*14,S.shape[0]*14),0);o=Image.new('RGB',(1300,620),(200,60,200));o.paste(im,(0,0),im);x=400
    for q in(O,C):
        q=q.copy();q[...,:3]=fix(q[...,:3]);i=Image.fromarray(q.round().astype(np.uint8),'RGBA').resize((33*10,37*10),0);o.paste(i,(x,0),i);x+=340
    for k in range(3):
        q=plant(k);q[...,:3]=fix(q[...,:3]);i=Image.fromarray(q.round().astype(np.uint8),'RGBA').resize((43*4,97*4),0);o.paste(i,(1080+k*0,0) if k==0 else (180*(k-1),200),i)
    pickle.dump([plant(k) for k in range(8)],open('C:/mvr_video/work/pp/plants.pkl','wb'));o.save('C:/mvr_video/work/m.png')
