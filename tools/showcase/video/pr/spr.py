import sys;sys.path.insert(0,'C:/mvr_video/work')
import numpy as np,pickle
from PIL import Image
from scipy import ndimage as nd
A=np.load('mF.npz')['m'][...,:3].astype(np.float32);BG=np.array([[216,243,228],[255,205,202]],np.float32)
print('bg',A[170,150],A[45,20],A[100,170])
def cell(x,y,w,h):
    a=A[y:y+h,x:x+w];d=np.minimum(np.abs(a-A[170,150]).sum(2),np.abs(a-np.array([255,204,200])).sum(2))<60;lb,_=nd.label(np.pad(d,1,constant_values=True));k=lb[0,0];m=(lb!=k)[1:-1,1:-1];return np.dstack([a,m*255.])
L=dict(rex0=(192,64),rex1=(208,64),shell=(224,64),egg0=(240,64),egg1=(256,64),egg2=(272,64),flat0=(192,80),flat1=(208,80),bare0=(224,80),bare1=(240,80),sit=(256,80),stem=(272,80),pink0=(288,64,32),pink1=(320,64,32),orange0=(288,80,32),orange1=(320,80,32),base0=(192,96,32,32),base1=(224,96,32,32),open=(256,96,32,32),shut=(288,96,32,32),blue0=(192,128),blue1=(208,128),green0=(224,128),green1=(240,128))
D={n:cell(*(v+(16,16)[len(v)-2:] if len(v)<4 else v)) for n,v in L.items()};pickle.dump(D,open('spr.pkl','wb'))
W=Image.new('RGB',(8*140,3*140),(255,0,255))
for i,(n,p) in enumerate(D.items()):
    im=Image.fromarray(p.astype(np.uint8)).resize((p.shape[1]*4,p.shape[0]*4),0);W.paste(im,(i%8*140+4,i//8*140+4),im)
W.save('zz.png')
