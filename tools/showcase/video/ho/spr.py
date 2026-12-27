import sys,numpy as np,pickle;sys.path.insert(0,'C:/mvr_video/work')
from ytspr import *
from PIL import Image
F=np.load('b.npy',mmap_mode='r');f=np.median(np.asarray(F[846:852:2]),0) if 0 else np.asarray(F[845])
B=dict(barrel0=(174,134,208,174),barrel1=(208,134,241,174),hound0=(242,134,269,161),hound1=(274,136,301,161),big0=(271,69,306,96),big1=(271,103,306,128),bee0=(116,112,139,130),bee1=(141,112,163,130))
D={n:cut(f,*b) for n,b in B.items()};pickle.dump(D,open('spr.pkl','wb'));W=Image.new('RGB',(1500,260),(120,60,160));x=0
for n,p in D.items():
    i=Image.fromarray(p.astype(np.uint8)).resize((p.shape[1]*6,p.shape[0]*6),0);W.paste(i,(x,0),i);x+=i.width+10;print(n,p.shape[:2],end=' ')
W.save('zz.png')
