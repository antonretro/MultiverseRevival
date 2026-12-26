"""median picture of every ground shape the map shows"""
import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np,pickle
from PIL import Image,ImageDraw
from pp_read import W,C,OX
import pp_layout as L,autotile as AT
T=[121 if (x,y) in L.g else 0 for y in range(L.H) for x in range(L.W)];B=AT.shape(T,L.W,L.H,0);inv={v+k:b for b,v in AT.BASE.items() for k in range(3)};base=[inv.get(i,i) for i in B]
D={}
for (x,y) in sorted(L.g):
    if x>=L.W:continue
    a=W[y*16:y*16+16,OX+x*16:OX+x*16+16];c=C[y*16:y*16+16,OX+x*16:OX+x*16+16]
    if a.shape[1]==16 and (c>=3).all():D.setdefault(base[y*L.W+x],[]).append((x,y,a))
if __name__=='__main__':
    print({k:len(v) for k,v in sorted(D.items())})
    o=Image.new('RGB',(16*5*18,len(D)*84),(40,40,90));d=ImageDraw.Draw(o)
    for r,(k,v) in enumerate(sorted(D.items())):
        d.text((2,r*84),str(k),fill='yellow')
        for c,(x,y,a) in enumerate(v[:16]):o.paste(Image.fromarray(a.astype(np.uint8)).resize((80,80),0),(40+c*84,r*84));d.text((42+c*84,r*84),f'{x},{y}',fill='white')
    o.save('C:/mvr_video/work/m.png');print(o.size)
