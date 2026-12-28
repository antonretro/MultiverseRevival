"""bgfind.py <frame rgb npy file> <index> <y0> <y1>: is this frame's backdrop one of our far backgrounds? best shift, share of equal pixels"""
import sys,os,glob,numpy as np
from PIL import Image
f=np.load(sys.argv[1],mmap_mode='r')[int(sys.argv[2])].astype(np.float32);B='C:/Users/Anthony/Downloads/Multiverse Revival/Data/'
P=glob.glob(B+'*/Resources/GameThemes/SM*/Sprite/FarBackground*esert*.png')+glob.glob(B+'Styles/*/Sprite/FarBackground*esert*.png')+glob.glob(B+'*/Resources/Sprite/FarBackground*esert*.png');R=[];S=(1024,1024)
seen=set()
def feat(a):return [np.fft.rfft2(a[...,c]-a[...,c].mean(),S) for c in range(3)]
q=f.copy();F=feat(q)
for p in P:
    a=np.asarray(Image.open(p).convert('RGBA')).astype(np.float32)
    if a.shape[0]>1024 or a.shape[1]>1024 or a.tobytes()[:9999]+str(a.shape).encode() in seen:continue
    seen.add(a.tobytes()[:9999]+str(a.shape).encode());al=a[...,3]>127;c=a[...,:3]*al[...,None];t=np.zeros((1024,1024,3),np.float32);hh,ww=a.shape[:2];w2=1024//ww*ww;t[:hh,:w2]=np.tile(c,(1,1024//ww,1))
    G=feat(t);v=np.fft.irfft2(sum(g*np.conj(x) for g,x in zip(G,F)),S);best=None
    for k in np.argsort(v.ravel())[-6:]:
        y,x=divmod(int(k),1024);yy=(np.arange(240)+y)%1024;xx=(np.arange(416)+x)%1024;d=np.abs(t[yy][:,xx]-f).max(2);s=float((d<22).mean());best=max(best or (0,),(s,x if x<512 else x-1024,y if y<800 else y-1024))
    R.append(best+(p.replace(B,''),a.shape[:2]))
for r in sorted(R,reverse=True)[:6]:print(r)
