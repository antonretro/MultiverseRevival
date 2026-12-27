import sys,numpy as np
from PIL import Image,ImageDraw
K,key,x0,x1,o=sys.argv[1],sys.argv[2],int(sys.argv[3]),int(sys.argv[4]),sys.argv[5];gain=float(sys.argv[6]) if len(sys.argv)>6 else 1.6;z=2
a=np.load(f'm{K}.npz')[key].astype(np.float32);a=a[4:] if K=='C' else a;a=255*np.clip(a*gain/255,0,1)**.8;n=(x1-x0)//2;W=Image.new('RGB',(n*32,2*496));d=ImageDraw.Draw(W,'RGBA')
for k in(0,1):
    b=x0+k*n;q=a[:,b*16:(b+n)*16].astype(np.uint8);W.paste(Image.fromarray(q).resize((q.shape[1]*z,q.shape[0]*z),0),(0,k*496+14))
    for x in range(n):
        d.text((x*32+2,k*496),str(b+x),fill='yellow');d.line((x*32,k*496+14,x*32,k*496+494),fill=(255,255,255,60))
    for y in range(15):d.line((0,k*496+14+y*32,n*32,k*496+14+y*32),fill=(255,255,255,60));d.text((1,k*496+16+y*32),str(y),fill='yellow')
W.save(o)
