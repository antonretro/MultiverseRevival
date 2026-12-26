"""one clean drawing per kit piece: line up all copies, a pixel belongs to the drawing when the copies agree although what lies behind differs"""
import numpy as np,pickle
from PIL import Image,ImageDraw
from scipy import ndimage as nd
from ct_kit import tpl,W,L
KIT={ # piece: (ref size, margins l,t,r,b, copies (x px,y px,flipH,flipV))
'canopy':('C',(44,36,24,24),[(956,0,0,0),(2028,32,0,0),(1452,16,0,0),(1900,0,0,0),(2303,0,1,0),(2444,194,0,1),(63,16,1,0),(1628,0,0,0)]),
'cluster':('E',(16,40,20,8),[(1197,0,0,0),(1927,175,1,1),(759,0,1,0),(519,175,1,1),(333,-32,0,0),(16,32,1,0),(511,0,1,0),(2575,0,1,0)]),
'bush':('B',(8,8,8,22),[(990,204,0,0),(367,204,1,0),(254,0,0,1)]),
'swirl':('S',(6,20,10,8),[(447,0,0,0),(1818,-32,1,0),(1775,0,0,0),(698,-16,1,0),(2671,172,0,1),(831,0,0,0),(1311,0,0,0),(170,204,1,1),(2282,188,1,1)]),
'curl':('K',(6,14,8,6),[(1362,0,0,0),(2092,208,1,1),(941,208,1,1),(461,208,1,1)])}
def refine(X,Y,fx,fy,p,m):       # +-2 px
    best=None;h,w=p.shape[:2]
    for dy in(-2,-1,0,1,2):
        for dx in(-2,-1,0,1,2):
            q=p[:,::-1] if fx else p;q=q[::-1] if fy else q;y0,x0=Y+dy,X+dx;a0,b0=max(0,-y0),max(0,-x0);h1=min(h,240-y0);w1=min(w,W.shape[1]-x0)
            a=W[y0+a0:y0+h1,x0+b0:x0+w1];t=q[a0:h1,b0:w1];mm=t[...,3]>0;g=(np.abs(a-t[...,:3].astype(int)).sum(2)[mm]<60).mean()
            if best is None or g>best[0]:best=(g,x0,y0)
    return best
def merge(name,verbose=True):
    ref,(ml,mt,mr,mb),cs=KIT[name];_,_,p=tpl(ref);h,w=p.shape[:2];Hh,Ww=h+mt+mb,w+ml+mr;S=np.full((len(cs),Hh,Ww,3),-1,int);pos=[]
    for k,(X,Y,fx,fy) in enumerate(cs):
        g,X,Y=refine(X,Y,fx,fy,p,None);pos.append((round(float(g),2),X,Y,fx,fy));u=np.arange(-ml,w+mr);v=np.arange(-mt,h+mb)
        wx=X+(w-1-u if fx else u);wy=Y+(h-1-v if fy else v);ok=(wy>=0)&(wy<240);okx=(wx>=0)&(wx<W.shape[1]);yy,xx=np.meshgrid(np.where(ok)[0],np.where(okx)[0],indexing='ij');S[k][yy,xx]=W[wy[yy],wx[xx]]
        S[k][S[k].sum(2)<3]=-1
    val=S[...,0]>=0;best=np.zeros((Hh,Ww),int);col=np.zeros((Hh,Ww,3))
    for k in range(len(cs)):
        d=(np.abs(S-S[k]).sum(3)<54)&val&val[k];c=d.sum(0)*val[k];m=c>best;mean=(S*d[...,None]).sum(0)/np.maximum(d.sum(0),1)[...,None];col[m]=mean[m];best=np.maximum(best,c)
    n=val.sum(0);r,gg,b=col[...,0],col[...,1],col[...,2]
    own=((r>70)&(r-gg>25)&(gg>b)&(r<238)&(b<112)&~((r>205)&(gg<112)))|(col.sum(2)<95)|((r>200)&(gg>120)&(gg<178)&(b<70))
    a=own&(best>=np.where(n>=5,3,np.minimum(2,n)))&(best/np.maximum(n,1)>.42);a=nd.binary_fill_holes(nd.binary_opening(a,iterations=1)|(a&(col.sum(2)<95)&nd.binary_dilation(nd.binary_opening(a,iterations=1),iterations=2)))
    lab,q=nd.label(a);a=lab==1+int(np.argmax(nd.sum(a,lab,range(1,q+1))))
    if verbose:print(name,pos)
    return np.dstack([col,a*255]),(ml,mt,w,h),pos
if __name__=='__main__':
    im=Image.new('RGB',(1300,760),(60,90,200));x=y=hh=0;out={}
    for n in KIT:
        p,info,pos=merge(n);out[n]=(p,info,pos);t=Image.fromarray(np.clip(p+.5,0,255).astype(np.uint8),'RGBA').resize((p.shape[1]*3,p.shape[0]*3),0)
        if x+t.width>1300:x=0;y+=hh+6;hh=0
        im.paste(t,(x,y),t);x+=t.width+6;hh=max(hh,t.height)
    pickle.dump(out,open('kit_art.pkl','wb'));im.save('kit.png')
