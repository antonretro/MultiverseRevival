"""mmgrid.py <map.npz> <x0> <x1> <out.png> [shift x] [shift y] [gamma] [scale]: a piece of a stitched room, enlarged, with tile numbers"""
import sys,numpy as np
from PIL import Image,ImageDraw
n,x0,x1,o=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]),sys.argv[4];sx,sy=(int(v) for v in (sys.argv[5:7]+['2','0'][len(sys.argv[5:7]):]));g=float(sys.argv[7]) if len(sys.argv)>7 else .4;s=int(sys.argv[8]) if len(sys.argv)>8 else 3
M=np.load(n)['M'][sy:,sx+x0*16:sx+x1*16];m=(255*(M/255)**g).clip(0,255).astype(np.uint8);i=Image.fromarray(m).resize((m.shape[1]*s,m.shape[0]*s),0);d=ImageDraw.Draw(i)
for x in range(0,m.shape[1],16):d.line([(x*s,0),(x*s,i.height)],fill=(0,90,160));d.text((x*s+2,1),str(x0+x//16),fill=(255,255,0),stroke_width=1,stroke_fill=(0,0,0))
for y in range(0,m.shape[0],16):d.line([(0,y*s),(i.width,y*s)],fill=(0,90,160));d.text((1,y*s+1),str(y//16),fill=(255,255,0),stroke_width=1,stroke_fill=(0,0,0))
i.save(o)
