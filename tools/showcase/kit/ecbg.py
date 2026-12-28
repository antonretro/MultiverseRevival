"""ecbg.py : Entangled Citadel's far background, clean: towers + little clouds (a third of the camera's speed) and the big clouds (half), both repeat every 512 pixels -> art/bg_<A|B|C>_towers.png, _clouds.png"""
import numpy as np,warnings,os
from PIL import Image
from scipy.ndimage import binary_dilation
warnings.simplefilter('ignore');D='C:/mvr_video/yt/ec/';os.makedirs(D+'art',exist_ok=True)
def fold(n,q,mask,col=None,per=512):
    """the most common look of each background pixel over all frames"""
    P=np.load(D+n+'_pos2.npy');F={k:np.load(D+chr(k)+'.npy',mmap_mode='r') for k in set(P[:,0])};fg=np.asarray(Image.open(D+n+'_fg.png'))[...,3]>0;no=binary_dilation(fg,iterations=2);w=no.shape[1]
    hud=np.ones((240,416),bool);hud[:46]=0;V=[[] for _ in range(per)];X=[];Y=[]
    st=np.full((len(P[::2]),240,per,3),np.nan,np.float32)
    for j,(k,i,x) in enumerate(P[::2]):
        f=np.asarray(F[k][i]).astype(np.float32);m=hud.copy();b=min(416,w-x);m[:,:b]&=~no[:,x:x+b]
        if mask is not None:m&=~mask(f,x)
        c=(int(np.floor(x*q))+np.arange(416))%per;g=np.where(m[...,None],f,np.nan);st[j][:,c]=g
    return np.nanmedian(st,0),np.isfinite(st[...,0]).sum(0)
if __name__=='__main__':
    o=Image.new('RGB',(1040,3*244),(255,0,255))
    for r,n in enumerate('ABC'):
        for c,q in enumerate((1/3,.5)):
            a,k=fold(n,q,None);Image.fromarray(np.nan_to_num(a).astype(np.uint8)).save(D+f'art/raw_{n}{c}.png');o.paste(Image.open(D+f'art/raw_{n}{c}.png'),(c*520,r*244))
    o.save(D+'raw.png')
