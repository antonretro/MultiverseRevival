"""draw the walls sharp: texture + 1 px outlines found in the video"""
import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np
from PIL import Image
from pp_wall import W,C,OX,TEX,TRI,look
import pp_layout as L
Y,X=np.mgrid[0:16,0:16];EMP=(255,)*3
LN={'l':X==0,'r':X==15,'t':Y==0,'b':Y==15,'/':X+Y==15,'\\':X==Y}
ROT=lambda m:np.roll(m,1,0)|np.roll(m,-1,0)|np.roll(m,1,1)|np.roll(m,-1,1)
half={'a':'/','d':'/','b':'\\','c':'\\'}
bg=~np.zeros((16,16),bool)
DM=np.zeros((L.H*16,L.W*16));_h=min(L.H*16,W.shape[0]);_t=np.tile(TEX,(L.H,L.W,1));_w=min(L.W*16,W.shape[1]-OX)
DM[:_h,:_w]=(_t[:_h,:_w]-W[:_h,OX:OX+_w]).sum(2);DM[:_h,:_w][C[:_h,OX:OX+_w]<3]=0
def prof(x,y,k):
    """darkness of the lines beside each other, -4..4 px around the wanted one"""
    ys,xs=np.nonzero(LN[k]);ys=ys+y*16;xs=xs+x*16;o=[]
    for d in range(-4,5):
        yy,xx=(ys+d,xs) if k in 'tb' else (ys,xs+d)
        ok=(yy>=0)&(yy<L.H*16)&(xx>=0)&(xx<L.W*16);o.append(np.median(DM[yy[ok],xx[ok]]) if ok.sum()>9 else 0)
    return np.array(o)
def dark(x,y,k):
    if (x,y) in L.covered:return 0
    p=prof(x,y,k);side=np.r_[p[:2],p[-2:]]
    if np.abs(side).max()>22:return 0
    return float(p[3:6].max()+np.sort(p[3:6])[1])
def build():
    im=np.zeros((L.H*16,L.W*16,4));lines=set();dk=[]
    sh=lambda c:TRI[L.wall[c]] if c in L.wall else None
    for (x,y),k in L.wall.items():
        s=im[y*16:y*16+16,x*16:x*16+16];m=TRI[k];s[m,:3]=TEX[m];s[m,3]=255
        if k in half:lines.add((x,y,half[k]))
        for e,(dx,dy),o in(('l',(-1,0),'r'),('r',(1,0),'l'),('t',(0,-1),'b'),('b',(0,1),'t')):
            n=(x+dx,y+dy)
            if k!='F' and not m[LN[e]].mean()>.6:continue
            nb=sh(n);open_=(n not in L.g and 0<=n[0]<L.W and 0<=n[1]<L.H) and (nb is None or nb[LN[o]].mean()<.6)
            if open_:lines.add((x,y,e))
            elif nb is not None and k=='F' and L.wall[n]=='F':
                v=dark(x,y,e)
                if v>62:lines.add((x,y,e));dk.append((x,y,e,round(v)))
        if k=='F':
            for e in '/\\':
                v=dark(x,y,e)
                if v>62:lines.add((x,y,e));dk.append((x,y,e,round(v)))
    lines={(x,y,e) for x,y,e in lines if not(e=='b' and (x,y+1,'t') in lines) and not (e=='r' and (x+1,y,'l') in lines)}
    lines|={(39,15,'l'),(42,18,'l'),(66,16,'l'),(66,17,'l'),(54,11,'l'),(55,8,'t'),(56,8,'t'),(57,8,'t')}      # seen in the big frames, partly covered in the map
    lines.discard((16,22,'\\'))          # the bones there, not a line
    lines={(x,y,e) for x,y,e in lines if not(e=='r' and (x+1,y,'l') in lines)}
    print('diagonals inside',sorted(l for l in lines if l[2] in '/\\' and L.wall.get(l[:2])=='F'))
    return im,lines,dk
if __name__=='__main__':
    im,lines,dk=build();print(len(dk),sorted(dk)[:80])
    col=(12,8,4)
    for x,y,e in lines:
        s=im[y*16:y*16+16,x*16:x*16+16];m=LN[e]&TRI[L.wall[x,y]];s[m,:3]=col
    np.save('pp/wall.npy',im)
    a=Image.fromarray(im.astype(np.uint8),'RGBA');b=Image.new('RGBA',a.size,(5,146,31,255));b.alpha_composite(a)
    r=Image.fromarray(W[0:400,OX:OX+1280].astype(np.uint8));o=Image.new('RGB',(1280,810));o.paste(b.convert('RGB'),(0,0));o.paste(r,(0,406));o.crop((180,0,1280,810)).resize((1650,1215),Image.LANCZOS).save('m.png')
