"""zoomx.py <out> <z> <map:x0,y0,w,h (px)> ... : crops with a 16 px ruler, one under the other"""
import sys,numpy as np
from PIL import Image,ImageDraw
z=int(sys.argv[2]);L=[]
for s in sys.argv[3:]:
    n,c=s.split(':');x,y,w,h=map(int,c.split(','));m=np.load(n+'.npz');m=m['m'];p=Image.fromarray(m[y:y+h,x:x+w].astype(np.uint8)).resize((w*z,h*z),0);o=Image.new('RGB',(w*z+30,h*z+14));o.paste(p,(30,14));d=ImageDraw.Draw(o)
    for X in range(-x%16,w,16):d.line((30+X*z,0,30+X*z,14+h*z),fill=(0,220,220));d.text((32+X*z,1),str(x+X),fill='white')
    for Y in range(-y%16,h,16):d.line((0,14+Y*z,30+w*z,14+Y*z),fill=(0,220,220));d.text((1,16+Y*z),str(y+Y),fill='yellow')
    L.append(o)
O=Image.new('RGB',(max(o.width for o in L),sum(o.height for o in L)));y=0
for o in L:O.paste(o,(0,y));y+=o.height
O.save(sys.argv[1]);print(O.size)
