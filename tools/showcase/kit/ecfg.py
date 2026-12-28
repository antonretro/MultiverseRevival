"""ecfg.py <area> <sky colours r,g,b ...> : castle (constant while the camera moves) apart from the far background -> <area>_fg.png (see-through sky), and the far background put together for each likely speed -> <area>_bg.png"""
import sys,numpy as np,warnings
from PIL import Image
warnings.simplefilter('ignore');D='C:/mvr_video/yt/ec/';n=sys.argv[1];SKY=[np.array([int(v) for v in s.split(',')],np.float32) for s in sys.argv[2:]]
P=np.load(D+n+'_pos2.npy');F={k:np.load(D+chr(k)+'.npy',mmap_mode='r') for k in set(P[:,0])};M=np.asarray(Image.open(D+n+'2.png')).astype(np.float32);H,w=M.shape[:2]
hit=np.zeros((H,w),np.float32);tot=np.zeros((H,w),np.float32);hud=np.ones((240,416),bool);hud[4:46,6:74]=0;hud[4:40,284:404]=0
last=None;SU=np.load(D+n+'_su.npy')
for (k,i,x),su in zip(P,SU):
    a=0;b=min(416,w-x);f=np.asarray(F[k][i])[:,:b].astype(np.float32);d=np.abs(f-M[:,x:x+b]).max(2);wt=1. if last is None or abs(x-last)>3 else .15;last=x;wt*=1 if su else .04
    hit[:,x:x+b]+=(d<34)*hud[:,:b]*wt;tot[:,x:x+b]+=hud[:,:b]*wt
ag=hit/np.maximum(tot,.01);np.save(D+n+'_ag.npy',ag);
from scipy.ndimage import binary_opening,binary_propagation
sc=np.min([np.abs(M-s).max(2) for s in SKY],0)<(15 if n=='A' else 26);
if n=='A':sc|=(np.abs(M-(255,228,207)).max(2)<16)&(np.arange(240)[:,None]>33)
sky=binary_propagation(binary_opening(sc,np.ones((4,4))),mask=sc);fg=(ag>.55)&~sky&(M.max(2)>1.5)
from scipy.ndimage import uniform_filter,label
c=uniform_filter(fg.astype(np.float32),3);fg=(fg&(c>.3))|(c>.78)
L,m=label(fg);z=np.bincount(L.ravel());fg&=z[L]>14
Image.fromarray(np.dstack([M,fg*255.]).astype(np.uint8)).save(D+n+'_fg.png')
