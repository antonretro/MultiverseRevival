"""tower.py: the two halves of the dark tower joined and lit evenly -> tow.npz, tow.png"""
import numpy as np
from PIL import Image,ImageDraw
from scipy.ndimage import maximum_filter,gaussian_filter
Y='C:/mvr_video/yt/l3/';a=np.load(Y+'dA.npz')['m'].astype(np.float32);b=np.load(Y+'dB.npz')['m'].astype(np.float32)
ga,gb=a.max(2),b.max(2);R=[]
for o in range(150,b.shape[0]-60):                      # a's row 0 = b's row o
    h=min(b.shape[0]-o,a.shape[0])
    p,q=ga[60:h,34:380],gb[o+60:o+h,34:380]
    if h<130:continue
    p=p-gaussian_filter(p,8);q=q-gaussian_filter(q,8);R.append((float((p*q).sum()/np.sqrt((p*p).sum()*(q*q).sum())),o))
R.sort(reverse=True);print(R[:4]);o=R[0][1]
H=o+a.shape[0];m=np.zeros((H,416,3),np.float32);m[:b.shape[0]]=b;A=np.zeros_like(m);A[o:]=a;k=gaussian_filter(A.max(2),6)>gaussian_filter(m.max(2),6);m[k]=A[k]
g=gaussian_filter(maximum_filter(m.max(2),13),8);e=np.clip(m*np.clip(200/np.maximum(g,8),1,7)[...,None],0,255).astype(np.uint8);np.savez(Y+'tow.npz',m=e);print(e.shape)
off=(H-0)%16
for t,(y0,y1) in enumerate(((0,420),(400,820),(800,H))):
    z=4;p=Image.fromarray(e[y0:y1]).resize((416*z,(y1-y0)*z),0);O=Image.new('RGB',(416*z+30,(y1-y0)*z+14));O.paste(p,(30,14));d=ImageDraw.Draw(O)
    for x in range(0,416,16):d.line((30+x*z,0,30+x*z,O.height),fill=(0,200,200));d.text((32+x*z,1),str(x//16),fill='white')
    for y in range(-(-y0//16)*16,y1,16):d.line((14,14+(y-y0)*z,O.width,14+(y-y0)*z),fill=(0,200,200));d.text((1,16+(y-y0)*z),str(y//16),fill='yellow')
    O.save(Y+f'tow{t}.png')
