"""the two pictures of the red flower, median over the close-up frames"""
import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np,pickle
from PIL import Image
from scipy import ndimage as nd
from pp_fix import fix
A=np.load('C:/mvr_video/work/pp/g_p2.npy').astype(float)
Y0,X0=364,796-19
def med(I):return np.median(np.stack([A[i][Y0-160:240,X0-653:X0-653+38] for i in I]),0)
a=med([0,1,7,8,16,17,24,25]);b=med([4,5,12,13,20,21,28,29])

def cutf(m,s):
    q=m[4:36,3:35];q=q.copy();S=np.stack([np.rot90(f,k) for f in(q,q[:,::-1]) for k in range(4)])
    green=(S[...,1]>S[...,0]+5);S[green]=np.nan;q=np.nanmedian(S,0)
    r=q[...,0]-q[...,1];stop=(r>56)|(q.sum(2)<165);lab,n=nd.label(~stop);ids=set(lab[0])|set(lab[-1])|set(lab[:,0])|set(lab[:,-1]);k=~np.isin(lab,list(ids-{0}))
    k&=nd.convolve(k.astype(int),np.ones((3,3)),mode='constant')>3;return np.dstack([q,k*255.])
F={'closed':cutf(a,'a'),'open':cutf(b,'b')}
if __name__=='__main__':
    pickle.dump(F,open('C:/mvr_video/work/pp/flowers.pkl','wb'));o=Image.new('RGB',(1640,800),(200,60,200))
    for k,p in enumerate(F.values()):
        q=p.copy();q[...,:3]=fix(q[...,:3]);i=Image.fromarray(q.round().astype(np.uint8),'RGBA').resize((320,320),0);o.paste(i,(k*340,0),i)
    import pp_layout as L
    from pp_read import W,C,OX
    x=0;y=330
    for sx,n,r in L.semi:
        p=Image.fromarray(W[r*16-3:r*16+32,OX+sx*16-4:OX+(sx+n)*16+4].astype(np.uint8));p=p.resize((p.size[0]*4,p.size[1]*4),0)
        if x+p.size[0]>1640:x=0;y+=150
        o.paste(p,(x,y));x+=p.size[0]+8
    o.save('C:/mvr_video/work/m.png')
