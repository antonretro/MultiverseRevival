"""vvbars.py <H1|H2|T> <L|V>: every fire bar, frame by frame: centre, length and angle (cells, degrees)"""
import sys,numpy as np
from scipy import ndimage as nd
from PIL import Image
V='C:/mvr_video/yt/vv/';m,k=sys.argv[1:3];M=np.asarray(Image.open(V+m+k+'.png')).astype(int);P=np.load(V+m+'_pos.npz')[k];y0=min(p[3] for q in 'LV' for p in np.load(V+m+'_pos.npz')[q]);x0=min(p[2] for q in 'LV' for p in np.load(V+m+'_pos.npz')[q]);F={n:np.load(V+n+'.npy',mmap_mode='r') for n in 'abcd'}
last=None
for n,i,x,y in P:
    f=np.asarray(F[chr(n)][i]).astype(int);x-=x0;y-=y0;red=(f[...,0]>150)&(f[...,1]<95)&(f[...,2]<95)&(np.abs(f-M[y:y+240,x:x+416]).sum(2)>90);red[:50,:75]=0;red[:44,300:]=0
    l,c=nd.label(nd.binary_dilation(red,iterations=4));o=[]
    for j in range(1,c+1):
        q=(l==j)&red;a,b=np.nonzero(q)
        if len(a)<70:continue
        z=np.stack([b-b.mean(),a-a.mean()]);w,e=np.linalg.eigh(np.cov(z));L=np.ptp(e[:,1]@z)
        if L<20 or w[0]>14:continue
        o.append(f'({(b.mean()+x)/16:.1f},{(a.mean()+y)/16:.1f}) L{L/16:.1f} {np.degrees(np.arctan2(e[1,1],e[0,1]))%180:.0f}')
    s=chr(n)+str(i)+': '+'  '.join(o)
    if o and i%int(sys.argv[3] if len(sys.argv)>3 else 1)==0:print(s)
