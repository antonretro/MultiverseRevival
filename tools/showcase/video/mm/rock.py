import sys,numpy as np
from PIL import Image,ImageDraw
from scipy import ndimage as nd
from cells import cl
def rock(n):
    z=np.load(f'mm/m{n}.npz');a=z['hi'].astype(np.float32);H,W=a.shape[0]//16,-(-a.shape[1]//16);b=np.zeros((H*16,W*16,3),np.float32);b[:,:a.shape[1]]=a[:H*16];a=b;r,g,B=a[...,0],a[...,1]+1,a[...,2]+1
    dark=(a.max(2)<130)&(a.sum(2)>18);R=dark&(B/g<1.6)&(g>24)&(np.abs(r-g)<13);S=dark&~R&(B/g>1.6)&(r/B<.75)&(r-g<14)&(a.max(2)<112)
    v=nd.uniform_filter(R*1.,9)-nd.uniform_filter(S*1.,9);k=nd.uniform_filter((R|S)*1.,9);return a,R,S,v,k,H,W
if __name__=='__main__':
    for n in sys.argv[1]:
        a,R,S,v,k,H,W=rock(n);o=cl(n);c=v.reshape(H,16,W,16).transpose(0,2,1,3);m=c[:,:,3:13,3:13].mean((2,3))
        L=[''.join(o[y][x] if o[y][x] in '#~?' else ':' if m[y,x]>.12 else ',' if m[y,x]>-.06 else '.' for x in range(W)) for y in range(H)];print(n);print('   '+''.join(str(x//10%10) if x%10==0 else ' ' for x in range(W)));[print('%2d '%y+l) for y,l in enumerate(L)]
        q=np.zeros(a.shape,np.uint8);q[S]=(30,30,120);q[R]=(190,190,190);e=~(R|S);q[e]=np.clip(a[e]*1.2,0,255);z=2;cols=60 if W>60 else W
        rows=-(-W//cols);I=Image.new('RGB',(cols*16*z,rows*(H*16*z+12)));d=ImageDraw.Draw(I)
        for t in range(rows):
            w=q[:,t*cols*16:(t+1)*cols*16];I.paste(Image.fromarray(w).resize((w.shape[1]*z,w.shape[0]*z),0),(0,t*(H*16*z+12)+12))
            for x in range(cols):d.line((x*16*z,t*(H*16*z+12)+12,x*16*z,t*(H*16*z+12)+12+H*16*z),fill=(0,110,0));d.text((x*16*z+2,t*(H*16*z+12)),str(t*cols+x),fill='white')
            for y in range(H):Y=t*(H*16*z+12)+12+y*16*z;d.line((0,Y,cols*16*z,Y),fill=(0,110,0));d.text((1,Y+2),str(y),fill='yellow')
        I.save(f'mm/rk{n}.png')
