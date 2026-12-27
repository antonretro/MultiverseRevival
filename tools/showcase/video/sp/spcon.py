import sys,numpy as np
from PIL import Image,ImageDraw
t0,t1,st,cols,out=float(sys.argv[1]),float(sys.argv[2]),float(sys.argv[3]),int(sys.argv[4]),sys.argv[5];K=[np.load(f'sp/v{k}.npz')['k'] for k in range(3)]
T=np.arange(t0,t1,st);W=[]
for t in T:
    i=int(round(t*3));k,j=divmod(i,210)
    if k<3 and j<len(K[k]):W.append((t,K[k][j]))
z=1920//cols/416;w,h=int(416*z),int(240*z);o=Image.new('RGB',(cols*(w+2),-(-len(W)//cols)*(h+2)),(90,0,90));d=ImageDraw.Draw(o)
for n,(t,q) in enumerate(W):x,y=n%cols*(w+2),n//cols*(h+2);o.paste(Image.fromarray(np.clip(q.astype(int)*1.5,0,255).astype(np.uint8)).resize((w,h),2),(x,y));d.text((x+w//2-14,y+2),f'{t:.1f}',fill=(255,255,0))
o.save(out);print(o.size)
