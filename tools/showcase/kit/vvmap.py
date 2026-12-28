"""vvmap.py: the light and the dark map of each stretch, whole height, HUD left out wherever the camera moved -> <m>.npz (L,V, seen counts)"""
import sys,numpy as np,warnings
from PIL import Image
warnings.simplefilter('ignore');V='C:/mvr_video/yt/vv/';m=sys.argv[1];P=np.load(V+m+'_pos.npz');F={n:np.load(V+n+'.npy',mmap_mode='r') for n in 'abcd'}
A=np.concatenate([P['L'],P['V']]);x0,y0=A[:,2].min(),A[:,3].min();w=416+A[:,2].max()-x0;h=240+A[:,3].max()-y0;out={}
# parts of the screen the display covers: hearts/score/time/key coins
HUD=np.zeros((240,416),bool);HUD[8:52,8:70]=1;HUD[8:40,288:402]=1
for k in 'LV':
    Q=P[k];Q=Q[::max(1,len(Q)//150)];M=np.full((h,w,3),np.nan,np.float32)
    for r in range(0,h,48):
        for c in range(0,w,64):
            L=[]
            for n,i,x,y in Q:
                x-=x0;y-=y0;t,b,l,e=max(r,y),min(r+48,y+240,h),max(c,x+3),min(c+64,x+415,w)
                if b<=t or e<=l:continue
                z=np.full((48,64,3),np.nan,np.float32);f=np.asarray(F[chr(n)][i][t-y:b-y,l-x:e-x]).astype(np.float32);f[HUD[t-y:b-y,l-x:e-x]]=np.nan;z[t-r:b-r,l-c:e-c]=f;L.append(z)
            if L:q=np.nanmedian(np.stack(L[::max(1,len(L)//40)]),0);M[r:r+48,c:c+64]=q[:h-r,:w-c]
    out[k]=M;Image.fromarray(np.nan_to_num(M).astype(np.uint8)).save(V+m+k+'f.png')
a,b=out['L'],out['V'];ok=~np.isnan(a[...,0])&~np.isnan(b[...,0]);s=(a.sum(2)>450)&ok;q=(b.sum(2)/a.sum(2))[s];print(m,a.shape,'unseen',[round(float(np.isnan(out[k][...,0]).mean()),3) for k in 'LV'],'dark/light',np.round(np.percentile(q,(10,25,50,75,90)),3));np.savez(V+m+'f.npz',**out)
