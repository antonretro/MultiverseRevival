"""ytgrid.py <map.npz> <out.png> <ty0> <ty1> <zoom> [tx0 tx1 dx dy]: map with tile numbers"""
import sys,numpy as np
from PIL import Image,ImageDraw,ImageFont
m=np.load(sys.argv[1])['m'][...,:3];o,a,b,z=sys.argv[2],int(sys.argv[3]),int(sys.argv[4]),int(sys.argv[5]);r=list(map(int,sys.argv[6:]))+[0]*4;x0,x1=(r[0],r[1]) if len(sys.argv)>7 else (0,m.shape[1]//16+1);dx,dy=(r[2],r[3]) if len(sys.argv)>9 else (0,0)
c=m[max(0,a*16+dy):b*16+dy,max(0,x0*16+dx):x1*16+dx];I=Image.fromarray(c).resize((c.shape[1]*z,c.shape[0]*z),0);L=Image.new('RGB',(I.width+30,I.height+16));L.paste(I,(30,16));d=ImageDraw.Draw(L);f=ImageFont.truetype('C:/mvr_2/data/ours/Resources/Font/ui-black.ttf',11)
for x in range(x0,x1+1):
    X=30+(x-x0)*16*z;d.line((X,16,X,L.height),fill=(255,0,255) if x%4==0 else (0,190,190));d.text((X+3,2),str(x),font=f,fill='white')
for y in range(a,b+1):
    Y=16+(y-a)*16*z;d.line((30,Y,L.width,Y),fill=(255,0,255) if y%4==0 else (0,190,190));d.text((4,Y+3),str(y),font=f,fill='white')
L.save(o);print(L.size)
