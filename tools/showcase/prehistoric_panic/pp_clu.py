"""group the ground cells that show the same picture"""
import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np,pickle
from PIL import Image,ImageDraw
from pp_read import W,C,OX
import pp_layout as L,autotile as AT
T=[121 if (x,y) in L.g else 0 for y in range(L.H) for x in range(L.W)];B=AT.shape(T,L.W,L.H,0);inv={v+k:b for b,v in AT.BASE.items() for k in range(3)}
base={(x,y):inv.get(B[y*L.W+x],B[y*L.W+x]) for x,y in L.g}
def run():
    cl=[];miss=[]
    for (x,y) in sorted(L.g):
        a=W[y*16:y*16+16,OX+x*16:OX+x*16+16].astype(float);c=C[y*16:y*16+16,OX+x*16:OX+x*16+16]
        if a.shape!=(16,16,3) or (c<3).any():miss.append((x,y));continue
        best=min(cl,key=lambda q:np.abs(np.median(np.stack(q['a'][:9]),0)-a).sum(2).mean(),default=None)
        if best is not None and np.abs(np.median(np.stack(best['a'][:9]),0)-a).sum(2).mean()<30:best['a'].append(a);best['c'].append((x,y))
        else:cl.append(dict(a=[a],c=[(x,y)]))
    return cl,miss
if __name__=='__main__':
    cl,miss=run();cl.sort(key=lambda q:(base[q['c'][0]],-len(q['c'])));print(len(cl),'pictures',len(miss),'unseen cells',miss)
    pickle.dump((cl,miss,base),open('C:/mvr_video/work/pp/clu.pkl','wb'))
    n=len(cl);o=Image.new('RGB',(16*100,(n//16+1)*122),(40,40,90));d=ImageDraw.Draw(o)
    for i,q in enumerate(cl):
        p=(i%16*100,i//16*122);o.paste(Image.fromarray(np.median(np.stack(q['a']),0).astype(np.uint8)).resize((96,96),0),p);d.text((p[0],p[1]+97),f"{i}: {base[q['c'][0]]} x{len(q['c'])}\n{q['c'][0]}",fill='white')
    o.save('C:/mvr_video/work/m.png');print(o.size)
