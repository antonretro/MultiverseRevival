import sys,time;sys.path.insert(0,'C:/mvr_video/work/kit')
import kb,importlib,numpy as np
from PIL import Image
from pixel import clean
n,x0,x1,col,near=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]),int(sys.argv[4]),float(sys.argv[5]);t=time.time()
m=importlib.import_module(n);A=m.A if hasattr(m,'A') else None
B,k=clean(A,col,near);print(n,A.shape,'cells',A.shape[0]*A.shape[1]//256,'tiles',k,round(time.time()-t,1),'s')
s=lambda Q:Image.fromarray(np.clip(Q[:240,x0*16:x1*16],0,255).astype(np.uint8)).resize(((x1-x0)*48,min(240,Q.shape[0])*3),0)
a,b=s(A),s(B);o=Image.new('RGB',(a.width,a.height*2+6),'white');o.paste(a,(0,0));o.paste(b,(0,a.height+6));o.save(f'px_{n}.png')
