import numpy as np
from PIL import Image
D='C:/mvr_video/yt/ec/art/'
def cells(n):
    a=np.asarray(Image.open(D+n+'_.png')).astype(int);h,w=15,a.shape[1]//16;G=np.empty((h,w),object)
    for y in range(h):
        for x in range(w):
            c=a[y*16:y*16+16,x*16:x*16+16].reshape(-1,4);o=c[:,3]>0;r,g,b=c[:,0],c[:,1],c[:,2];gr=o&(g>r+15)&(g>90);li=o&(r>220)&(g>140);da=o&~gr&(r<=200)
            G[y,x]='.' if o.mean()<.35 else 'g' if gr.mean()>.5 else '#' if li.mean()>.33 else '+' if gr.mean()>.25 else 'd' if li.mean()<.2 else '?'
    return G
if __name__=='__main__':
    for n in 'ABC':
        G=cells(n);W=G.shape[1]
        for x0 in range(0,W,84):
            print(n,x0);print('   '+''.join(str((x//10)%10) if x%10==0 else ' ' for x in range(x0,min(W,x0+84))))
            for y in range(15):print('%2d '%y+''.join(G[y,x0:x0+84]))
