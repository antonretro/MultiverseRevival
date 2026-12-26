"""draw the stage from the recovered parts (no decorations): for checking and for cutting decorations out"""
import numpy as np,pickle,ct_layout as L
from ct_art import owners
g,o2=pickle.load(open('ct_tiles.pkl','rb'));BG=np.load('bg_final.npz')
def put(im,t,x,y):
    h,w=t.shape[:2];y0,x0=max(0,-y),max(0,-x);h=min(h,im.shape[0]-y);w=min(w,im.shape[1]-x)
    if h<=y0 or w<=x0:return
    s=t[y0:h,x0:w];d=im[y+y0:y+h,x+x0:x+w];m=s[...,3]>127;d[m]=s[m][:,:3]
def tiles(im):
    for k,x,w,top,body in L.semi:
        if (x,top)==(54,9):continue
        semi(im,k,x,w,top,body)
    for x0,y0,w,h in L.solid:
        for r in range(h):
            for c in range(w):put(im,o2['W',(0 if r==0 else 6 if r==h-1 else 3)+(0 if c==0 else 2 if c==w-1 else 1)],(x0+c)*16,(y0+r)*16)
    semi(im,'D',54,8,9,0)
    O=owners()
    from autotile import shape
    T=[121 if (x,y) in L.g else 0 for y in range(L.H) for x in range(L.W)];S=shape(T,L.W,L.H,47)
    for (x,y) in L.g:put(im,g[S[y*L.W+x]],x*16,y*16)
def semi(im,k,x,w,top,body):
    for r in range(L.H-top):
        for c in range(w):
            odd=(c+r)&1
            p=((0 if c==0 else 2 if c==w-1 else 1) if r==0 and not body else (3 if odd else 6) if c==0 else (5 if odd else 8) if c==w-1 else (4 if odd else 7));put(im,o2[k,p],(x+c)*16,(top+r)*16)
if __name__=='__main__':
    from PIL import Image
    im=np.zeros((240,L.W*16,3));im[:]=(60,90,200);tiles(im);W=np.asarray(Image.open('ct10_world.png'))[2:242]
    out=Image.new('RGB',(1424,4*484));A=Image.fromarray(np.clip(im+.5,0,255).astype(np.uint8));B=Image.fromarray(W)
    for k,(a,b) in enumerate(((2,46),(46,90))):
        out.paste(A.crop((a*16,0,b*16,240)).resize((1408,480),0),(0,k*968));out.paste(B.crop((a*16,0,b*16,240)).resize((1408,480),0),(0,k*968+484))
    out.save('model.png');A.save('model_raw.png')
