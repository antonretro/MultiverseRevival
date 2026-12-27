"""gr.py: each map on its 16 px grid: phase by the ground's straight white edges; pictures with cell numbers, 40 columns a strip"""
import numpy as np,sys
from PIL import Image,ImageDraw
def load(n):
    z=np.load(f'pp/m{n}.npz');return z['m'],z['hi'],z['n'],z['p']
def phase(n):
    m,hi,c,p=load(n);g=np.log(m.astype(np.float32).sum(2)+20);k=(c>0)
    dy=np.abs(np.diff(g,axis=0))*(k[1:]&k[:-1]);dx=np.abs(np.diff(g,axis=1))*(k[:,1:]&k[:,:-1]);r=(dy>.9).sum(1);s=(dx>.9).sum(0)
    return [int(r[i::16].sum()) for i in range(16)],[int(s[i::16].sum()) for i in range(16)]
PH=dict(A=(0,0),B=(0,0),C=(0,0),D=(0,0),E=(0,0),R=(0,0))
def pic(n,oy,ox,out,x0=0,cols=40,y0=0,rows=99,z=3,gain=1.3,which=0):
    a=load(n)[which];a=a[(oy%16)+y0*16:,(ox%16)+x0*16:][:rows*16,:cols*16];h,w=a.shape[0],a.shape[1];I=Image.fromarray(np.clip(a.astype(int)*gain,0,255).astype(np.uint8)).resize((w*z,h*z),0);d=ImageDraw.Draw(I)
    for x in range(0,w//16+1):d.line((x*16*z,0,x*16*z,h*z),fill=(0,140,0));d.text((x*16*z+2,0),str(x+x0),fill=(255,255,0))
    for y in range(0,h//16+1):d.line((0,y*16*z,w*z,y*16*z),fill=(0,140,0));d.text((1,y*16*z+10),str(y+y0),fill=(0,255,255))
    I.save(out)
if __name__=='__main__':
    for n in 'ABCDER':r,s=phase(n);print(n,'rows',np.argsort(r)[::-1][:4],np.sort(r)[::-1][:4],'cols',np.argsort(s)[::-1][:4],np.sort(s)[::-1][:4])
