"""ectower.py : the see-through towers of Entangled Citadel's sky: seen over a black and over an orange sky, so colour and strength follow exactly -> art/towers.png (512 wide, repeats)"""
import numpy as np
from PIL import Image
from collections import Counter
D='C:/mvr_video/yt/ec/';d=np.asarray(Image.open(D+'D.png').convert('RGB')).astype(np.float32);a=np.asarray(Image.open(D+'art/raw_A0.png').convert('RGB')).astype(np.float32);SA=np.array([255,175,105.])
X=286;Y=62;W=36;H=74;t=d[Y:Y+H,X:X+W];best=None
for x in range(280,296):
    for y in range(56,72):
        q=a[y:y+H,x:x+W];m=(np.abs(q-SA).max(2)>14);n=t.max(2)>24;e=(m!=n)[:50].mean()
        if best is None or e<best[0]:best=(e,x,y)
print(best);e,x,y=best;q=a[y:y+H,x:x+W]
al=1-np.median((q-t)/SA,2);print('strengths',Counter(np.round(al[:50],1).ravel().tolist()).most_common(8))
if __name__=='__main__':
    for r in(0,3,8,14,20,30,31,32,33,34,35,36,37,38,46):print(r,' '.join('%3d'%v for v in t[r].mean(1)))
    Image.fromarray(np.concatenate([t,q],1).astype(np.uint8)).resize((W*2*10,H*10),0).save(D+'t.png')
