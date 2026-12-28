import sys,time;sys.path.insert(0,'C:/mvr_video/work/kit')
import numpy as np
from PIL import Image
from pixel import clean
n,x,y,w,h,col,near=sys.argv[1],*[int(v) for v in sys.argv[2:7]],float(sys.argv[7]);A=np.load(f'px/{n}.npy').astype(np.float32);A=A[:A.shape[0]//16*16,:A.shape[1]//16*16];t=time.time()
B,k=clean(A,col,near);np.save(f'px/{n}_new.npy',B);print(n,'cells',A.size//768,'tiles',k,round(time.time()-t,1),'s')
s=lambda Q:Image.fromarray(np.clip(Q[y:y+h,x:x+w],0,255).astype(np.uint8)).resize((w*3,h*3),0)
a,b=s(A),s(B);o=Image.new('RGB',(a.width,a.height*2+6),'white') if w>h*1.2 else Image.new('RGB',(a.width*2+6,a.height),'white');o.paste(a,(0,0));o.paste(b,(0,a.height+6) if w>h*1.2 else (a.width+6,0));o.save(f'px/t_{n}.png')
