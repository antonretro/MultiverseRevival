"""vvgrid.py <map> <out> [c0 c1 r0 r1 zoom]: the stitched map with cell numbers"""
import sys
from PIL import Image,ImageDraw
V='C:/mvr_video/yt/vv/';I=Image.open(V+sys.argv[1]+'.png').convert('RGB');a=[int(v) for v in sys.argv[3:]]+[None]*5
c0,c1,r0,r1,k=a[0] or 0,a[1] or I.width//16,a[2] or 0,a[3] or I.height//16,a[4] or 2;OY=int(__import__('os').environ.get('OY','0'))
I=I.crop((c0*16,r0*16+OY,c1*16,r1*16+OY)).resize(((c1-c0)*16*k,(r1-r0)*16*k),0);d=ImageDraw.Draw(I)
for c in range(c0,c1):d.line(((c-c0)*16*k,0,(c-c0)*16*k,I.height),fill=(0,110,200) if c%5 else (255,60,0));d.text(((c-c0)*16*k+2,1),str(c),fill=(255,255,0))
for r in range(r0,r1):d.line((0,(r-r0)*16*k,I.width,(r-r0)*16*k),fill=(0,110,200) if r%5 else (255,60,0));d.text((1,(r-r0)*16*k+1),str(r),fill=(0,255,255))
I.save(sys.argv[2])
