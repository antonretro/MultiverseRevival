"""texture period and median tile of the two rocks"""
import numpy as np
from PIL import Image
import sys;sys.path.insert(0,'C:/mvr_video/work/pp')
from pp_read import W,C,OX,OY,cls
def cells(kind,H=25,N=80):
    o=[]
    for y in range(H):
        for x in range(N):
            a=W[y*16:y*16+16,OX+x*16:OX+x*16+16];c=C[y*16:y*16+16,OX+x*16:OX+x*16+16]
            if a.shape[1]<16 or (c<3).any():continue
            l,d,g,b=cls(a)
            if (d if kind=='w' else l)>.93:o.append((x,y,a))
    return o
if __name__=='__main__':
    for k in 'wl':
        o=cells(k);A=np.stack([a for *_,a in o]);print(k,len(o))
        # group: how alike are cells at the same (x%p, y%p)
        for px in(1,2,3,4):
            for py in(1,2,3,4):
                G={}
                for (x,y,a) in o:G.setdefault((x%px,y%py),[]).append(a)
                e=np.mean([np.abs(np.stack(v)-np.median(np.stack(v),0)).sum(3).mean() for v in G.values() if len(v)>3]);print(px,py,round(float(e),1),end='  ')
            print()
        M=np.median(A,0);ims=[M]+[a for *_,a in o[:47]]
        im=np.concatenate([np.concatenate(ims[r*16:r*16+16],1) for r in range(3)],0);Image.fromarray(im.astype(np.uint8)).resize((256*6,48*6),0).save(f'pp/tex_{k}.png')
