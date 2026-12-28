"""tilefind.py <map.npz> <name:x,y> ...: which 16x16 cell of any tile sheet we have looks like this cell of a video map"""
import sys,time,glob,os,hashlib,numpy as np
from PIL import Image
from concurrent.futures import ThreadPoolExecutor
R=['C:/Users/Anthony/Downloads/Multiverse Revival/Data/','C:/mvr_restored832/']
T0=time.time();K,N,PRE=int(os.environ.get('K',0)),int(os.environ.get('N',1)),tuple(os.environ.get('PRE','tile').split(','));P=[];seen=set();dup=set()
for r in R:
    for d,_,fs in os.walk(r):
        for f in fs:
            if f.lower().endswith('.png') and f.lower().startswith(PRE):
                q=os.path.join(d,f);k=(f,os.path.getsize(q))
                if k not in dup:dup.add(k);P.append(q)
ALL=len(P);P=P[K::N]
def load(p):
    try:a=np.asarray(Image.open(p).convert('RGBA')).astype(np.float32)
    except Exception:return None
    h,w=a.shape[0]//16,a.shape[1]//16
    if h*w>8192 or not h*w:return None
    c=a[:h*16,:w*16].reshape(h,16,w,16,4).transpose(0,2,1,3,4).reshape(h*w,256,4);return p,w,c
m=np.load(sys.argv[1])['m'].astype(np.float32);Q=[]
for s in sys.argv[2:]:n,c=s.split(':');x,y=map(int,c.split(','));Q.append((n,m[y*16:y*16+16,x*16:x*16+16].reshape(256,3)))
B={n:[] for n,_ in Q}
if 1:
    for p in P:
        if time.time()-T0>50:print('time',p);break
        r=load(p)
        if not r:continue
        p,w,c=r;h=hashlib.md5(c.tobytes()).digest()
        if h in seen:continue
        seen.add(h);al=c[...,3]>127;ok=al.sum(1)>200
        for n,q in Q:
            e=np.where(al[...,None],np.abs(c[...,:3]-q[None]),60).mean((1,2));e[~ok]=999;k=int(e.argmin());B[n].append((round(float(e[k]),1),k,p.replace('C:/Users/Anthony/Downloads/Multiverse Revival/Data/','').replace('Resources/GameThemes/','')))
print(len(P),'of',ALL,'sheets, %.0f s'%(time.time()-T0))
for n in B:print(n,sorted(B[n])[:4])
