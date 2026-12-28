"""film2.py <prefix> <out.png> <first> <last> <n> [base]: n frames of a run of 330-frame pieces, 4 across"""
import sys,numpy as np
from PIL import Image,ImageDraw
p,o,a,b,n=sys.argv[1],sys.argv[2],*map(int,sys.argv[3:6]);base=int(sys.argv[6]) if len(sys.argv)>6 else 0;O=Image.new('RGB',(4*420,-(-n//4)*244));d=ImageDraw.Draw(O);F={}
for k,i in enumerate(np.linspace(a,b,n).astype(int)):
    q,r=divmod(int(i),330);q+=base
    if q not in F:F[q]=np.load(f'{p}{q}.npy',mmap_mode='r')
    O.paste(Image.fromarray(np.asarray(F[q][r])),(k%4*420,k//4*244));d.text((k%4*420+70,k//4*244+2),str(i),fill='red')
O.save(o)
