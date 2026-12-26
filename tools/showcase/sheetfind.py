"""which tile sheet do we already have that holds this stage's tiles? sheetfind.py <world png> x y [x y ...]  (tile corners, px)"""
import sys,os,glob,numpy as np
from PIL import Image
W=np.asarray(Image.open(sys.argv[1]).convert('RGB')).astype(int);pts=[(int(a),int(b)) for a,b in zip(sys.argv[2::2],sys.argv[3::2])]
R=['C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/Users/Anthony/Downloads/Multiverse Revival/Data','C:/mvr_restored832/Resources','C:/mvr_sweep/r2data','C:/mvr_2/data/ours']
fs=[]
for r in R:
    for d,_,n in os.walk(r):fs+=[os.path.join(d,f) for f in n if f.lower().startswith('tile') and f.lower().endswith('.png')]
print(len(fs),'sheets');res=[]
for f in fs:
    try:a=np.asarray(Image.open(f).convert('RGBA')).astype(int)
    except Exception:continue
    if a.shape[1]!=256:continue
    h=a.shape[0]//16*16;c=a[:h].reshape(h//16,16,16,16,4).transpose(0,2,1,3,4).reshape(-1,16,16,4);op=(c[...,3]>0).mean((1,2))>.9;c=c[op][...,:3]
    if not len(c):continue
    s=0;L=[]
    for x,y in pts:
        t=W[y:y+16,x:x+16];e=np.abs(c-t).sum(3).mean((1,2));L.append(round(float(e.min()),1));s+=min(e.min(),200)
    res.append((s/len(pts),f.replace('\\','/')[-90:],L))
res.sort(key=lambda r:r[0]);[print(round(r[0],1),r[1],r[2]) for r in res[:8]]
