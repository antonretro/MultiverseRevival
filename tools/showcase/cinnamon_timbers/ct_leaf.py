import numpy as np
from PIL import Image,ImageDraw
F=np.load('ct10.npy',mmap_mode='r');P=np.load('ct10_pos.npy').round().astype(int)
# where the leaf at tile 41.4 goes, and others: small moving brown things against the flat hill colour / plain sky
o=Image.new('RGB',(1600,1100));d=ImageDraw.Draw(o);n=0
W=np.asarray(Image.open('sharp_world.png')).astype(int)
import scipy.ndimage as nd
T=[]
for i in range(60,430):
    f=np.asarray(F[i]).astype(int);X=P[i,0]+1
    if X+420>W.shape[1]:break
    w=W[:,X:X+f.shape[1]];ww=w.shape[1];df=np.abs(f[:,:ww]-w).sum(2)
    c=f[:,:ww];leaf=(df>70)&(c[...,0]>c[...,2]+25)&(c[...,0]<190)&(c[...,1]<120)&(c[...,0]>c[...,1]+20)&(c.sum(2)>90)
    lab,k=nd.label(nd.binary_closing(leaf,iterations=1))
    for j,s in enumerate(nd.find_objects(lab)):
        h,w_=s[0].stop-s[0].start,s[1].stop-s[1].start;ar=(lab[s]==j+1).sum()
        if 4<=h<=11 and 6<=w_<=16 and ar>22:
            y,x=s[0].start+h//2,s[1].start+w_//2
            q=df[max(0,y-11):y+12,max(0,x-12):x+13]>70
            if (q.sum()-ar)<30 and 12<y<228 and 14<x<ww-14:T.append((i,x+X,y,w_,h))
print(len(T));print([(t[0],t[1],t[2]) for t in T][:140])
for t in T[::max(1,len(T)//70)][:70]:
    i,x,y=t[:3];o.paste(Image.fromarray(np.asarray(F[i][y-10:y+10,x-P[i,0]-1-12:x-P[i,0]-1+12])).resize((156,130),0),(n%10*160,n//10*150));d.text((n%10*160,n//10*150+132),f'{i} {x},{y}',fill='white');n+=1
o.save('m.png')
