"""the far forest: 512 px wide, half speed. The two bright rooms show nearly all of it; the caves (0.36 as bright) fill what stands in front there"""
import sys,numpy as np;sys.path.insert(0,'mm')
from PIL import Image
from scipy import ndimage as nd
from sheet import get
from rock import rock
def sky(a,k=1.):
    r,g,b=[a[...,i]/k for i in range(3)];m=(b>r+4)&(b>g+8)&(r<72)&(g<62)&(b<135)&(b>18)&(g<r+14);return nd.binary_opening(m,np.ones((3,3)))
def main():
    H,W=240,512;num=np.zeros((H,W,3));den=np.zeros((H,W))
    for n,x0 in(('E',0),('R',208)):
        a=np.load(f'mm/m{n}.npz')['m'].astype(np.float32)[:240,:416];m=sky(a);m=nd.binary_closing(m,np.ones((3,3)))&(a.sum(2)>25);R=nd.binary_dilation((a[...,1]>60)&(a[...,2]/(a[...,1]+1)<1.6),iterations=2);m&=~R
        if n=='R':m[56:176,78:340]=False;m[14:62,75:300]=False
        for y0,y1,q0,q1 in((8,36,8,64),(8,42,190,228),(8,56,290,410)):m[y0:y1,q0:q1]=False
        for x in range(416):
            X=(x0+x)%W;k=m[:,x];num[k,X]+=a[k,x]*50;den[k,X]+=50
    for n in 'ABC':
        z=np.load(f'mm/m{n}.npz')
        for i,p in list(zip(z['i'],z['p']))[::9]:
            a=get(int(i)).astype(np.float32);m=sky(a,.36);m[:58]&=False if 0 else m[:58];m[8:40,8:66]=False;m[8:44,188:232]=False;m[8:58,288:412]=False;m[222:]=False;far=(a.sum(2)<75);m&=far;c=int(round(p[0]*.5));X=(c+np.arange(416))%W;num[:,X]+=(a/.36)*m[...,None]*.02;den[:,X]+=m*.02
    o=num/np.maximum(den,1e-6)[...,None];print('seen',(den>0).mean(),'bright',(den>=50).mean());np.savez_compressed('mm/bg.npz',o=o.astype(np.float32),d=den.astype(np.float32));q=o.copy();q[den==0]=(255,0,0);q[(den>0)&(den<50)]+=(0,40,0);Image.fromarray(np.clip(q*2,0,255).astype(np.uint8)).resize((1536,720),0).save('mm/bg.png')
main()
