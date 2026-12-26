"""the video's colours -> the game's own: fitted on flat colours of the stock blocks that stand in the stage"""
import numpy as np
from PIL import Image
from collections import defaultdict
S='C:/Users/Anthony/Downloads/Multiverse Revival/Data/Styles/SMW DEMO2/Sprite/'
T=np.asarray(Image.open(S+'TileOverworld.png').convert('RGBA')).astype(float);W=np.asarray(Image.open('C:/mvr_video/work/pp/world.png')).astype(float)
def tl(i):return T[i//16*16:i//16*16+16,i%16*16:i%16*16+16]
D=defaultdict(list)
def add(a,X0,Y0):
    for y in range(a.shape[0]):
        for x in range(a.shape[1]):
            if a[y,x,3]<200:continue
            same=sum(0<=y+dy<a.shape[0] and 0<=x+dx<a.shape[1] and (a[y+dy,x+dx]==a[y,x]).all() for dy,dx in((0,1),(1,0),(0,-1),(-1,0)))
            if same>=3:D[tuple(a[y,x,:3].astype(int))].append(W[Y0+y,X0+x])
for i,l in {64:((15,11),(16,11),(17,11),(42,4),(43,4),(44,4),(66,20),(67,20)),152:((12,19),(13,19),(75,12),(76,12),(77,12))}.items():
    for x,y in l:add(tl(i),28+x*16,y*16)
for k,v in D.items():print(k,len(v),np.median(v,0))
pi=[f for f in __import__('os').listdir(S) if 'ipe' in f];print(pi)
Image.open('C:/mvr_video/work/pp/world.png').crop((28+39*16-4,21*16,28+41*16+8,25*16)).resize((44*8,64*8),0).save('C:/mvr_video/work/m.png')
from collections import Counter
print(Counter(map(tuple,T[T[...,3]>200][:,:3].astype(int))).most_common(40))
w=W[22*16:25*16,28+39*16:28+41*16].reshape(-1,3);print(Counter(map(tuple,(w//6*6).astype(int))).most_common(10))
