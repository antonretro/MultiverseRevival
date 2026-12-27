import sys,numpy as np,pickle;sys.path.insert(0,'C:/mvr_video/work')
from ytspr import *
from PIL import Image
F=np.load('b.npy',mmap_mode='r');D=pickle.load(open('spr.pkl','rb'));W=Image.new('RGB',(1500,420),(120,60,160));x=0
for k,i in enumerate(range(842,914,4)):W.paste(Image.fromarray(np.asarray(F[i])[122:156,20:62]).resize((126,102),0),(k%11*130,k//11*106))
C=[]
for i in range(842,914,3):
    try:C.append(cut(F[i],22,122,60,156,45))
    except Exception:pass
C=[c for c in C if 13<=c.shape[0]<=20 and 17<=c.shape[1]<=22];C.sort(key=lambda c:c.shape);print([c.shape[:2] for c in C]);U={}
for c in C:U.setdefault(c.shape[:2],[]).append(c)
b=sorted(U.items(),key=lambda q:-len(q[1]))[:2];D['bee0'],D['bee1']=[q[1][len(q[1])//2] for q in b]
for c in(D['bee0'],D['bee1']):
    i=Image.fromarray(c.astype(np.uint8)).resize((c.shape[1]*8,c.shape[0]*8),0);W.paste(i,(x,230),i);x+=i.width+10
pickle.dump(D,open('spr.pkl','wb'));W.save('zz.png')
