"""ppcmp.py: the author's video (left) next to ours (right), same place"""
import sys,subprocess,os;sys.path[:0]=['C:/mvr_video/work/kit'];import numpy as np
from PIL import Image
L='C:/mvr_video/out/levels/Peppermint Peak (recreation).sfmb_map';M='C:/mvr_video/yt/lb/pp/m%s.npz'
V=[('A',0,0,98,10),('A',0,420,40,10),('B',1,0,480,0),('B',1,560,0,0),('C',2,150,0,0),('C',2,812,0,0),('D',3,0,40,0),('E',4,60,0,0)]
R=[]
for n,k,x,y,oy in V:
    m=np.load(M%n)['hi'];x=min(x,m.shape[1]-416);y=min(y,m.shape[0]-240);a=m[y:y+240,x:x+416]
    subprocess.run([sys.executable,'C:/mvr_video/work/kit/sub.py',L,str(k),str(x),str(y+oy*16+(0 if n!='E' else 0)),'200'],capture_output=True)
    b=np.asarray(Image.open('C:/mvr_video/work/m.png').convert('RGB'));b=np.asarray(Image.fromarray(b).resize((832,480),0))[::2,::2]
    R.append(np.hstack([a.astype(np.uint8),np.full((240,6,3),255,np.uint8),b[:240,:416]]))
for i in(0,4):Image.fromarray(np.vstack(R[i:i+4])).resize((1257,1440),0).save(f'C:/mvr_video/work/cmp{i//4}.png')
