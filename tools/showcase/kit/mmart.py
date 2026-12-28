"""mmart.py: Moonlit Maroon's own pictures (moon, web, vines), pixel by pixel out of the video, every colour flat"""
import os,numpy as np
from PIL import Image
from scipy import ndimage as nd
V='C:/mvr_video/yt/mm/';O=V+'art/';os.makedirs(O,exist_ok=True)
def flat(ps,tol=26):
    """each picture's colours snapped to a few flat ones (most common first)"""
    P=np.concatenate([p[p[...,3]>127][:,:3] for p in ps]);u,c=np.unique((P/6).round()*6,axis=0,return_counts=True);pal=[]
    for i in np.argsort(-c):
        if all(np.abs(u[i]-q).sum()>tol for q in pal):pal.append(u[i])
    pal=np.array([P[np.abs(P-q).sum(1)<tol].mean(0) if (np.abs(P-q).sum(1)<tol).any() else q for q in pal]).clip(0,255);print(len(pal),'colours')
    for p in ps:
        m=p[...,3]>127;p[m,:3]=pal[np.abs(p[m][:,None,:3]-pal[None]).sum(2).argmin(1)];p[~m]=0
    return [p.astype(np.uint8) for p in ps]
def cut(p):
    m=(p[...,1]>75)|(p.sum(2)<60);m=nd.binary_fill_holes(m);l,n=nd.label(m);m=l==1+np.argmax(nd.sum(m,l,range(1,n+1)));return np.dstack([p,m*255.])
C=np.load(V+'c.npy',mmap_mode='r')
def giant(i):return np.asarray(C[i]).astype(np.float32)[19:113:4,164:254:4]
op,sh=27,100   # frames with the eyes open / shut
for k,m in enumerate(flat([cut(giant(op)),cut(giant(sh))])):Image.fromarray(m).save(O+f'moon{k}.png')
A=np.load(V+'a.npy',mmap_mode='r');f=np.median(np.stack([np.asarray(A[i]) for i in range(74,100,2)]),0)
w=f[161:193,18:50];b=w.reshape(-1,3)[w.sum(2).argmax()];m=np.abs(w-b).sum(2)<np.abs(np.array([216,116,95])-b).sum()*.5;web=np.zeros((32,32,4),np.uint8);web[m]=(*b.astype(int),255);Image.fromarray(web).save(O+'web.png')
i=Image.open("C:/Users/Anthony/Downloads/Multiverse Revival/Data/v7.25/Resources/GameThemes/SMO/Sprite/MapObject.png").convert('RGBA');v=i.crop((51,104,62,124));v.save(O+'vine.png')
o=Image.new('RGBA',(900,320),(150,60,60,255));x=0
for n in('moon0','moon1','web','vine'):q=Image.open(O+n+'.png');q=q.resize((q.width*9,q.height*9),0);o.alpha_composite(q,(x,0));x+=q.width+10
o.convert('RGB').save(V+'art.png')
