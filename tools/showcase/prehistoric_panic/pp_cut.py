"""cut the scenery out of the map: flood from outside, stopped by the dark outline"""
import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np,pickle
from PIL import Image,ImageDraw
from scipy import ndimage as nd
from pp_fix import fix
W=np.asarray(Image.open('C:/mvr_video/work/pp/world.png')).astype(float)
def cut(a,T=150,sides='tlr',keep=1,ref=None,d=40,kind=None,lr=0):
    r,g,b=a[...,0],a[...,1],a[...,2]
    if kind=='notgreen':stop=~(g>np.maximum(r,b)+22)|(a.sum(2)<75)
    elif kind=='red':stop=(r-g>56)|(a.sum(2)<185)
    elif ref is None:stop=a.sum(2)<T
    else:stop=np.min([np.abs(a-np.array(r)).sum(2) for r in ref],0)>d
    if lr:
        for q in range(3):stop[q]=True;stop[q,:np.nonzero(a[q].sum(1)<190)[0].min()]=False;stop[q,np.nonzero(a[q].sum(1)<190)[0].max()+1:]=False
        sides='lrb'
    lab,n=nd.label(~stop);ids=set()
    for s in sides:ids|=set(lab[{'t':np.s_[0,:],'b':np.s_[-1,:],'l':np.s_[:,0],'r':np.s_[:,-1]}[s]])
    m=~np.isin(lab,list(ids-{0}));m&=nd.convolve(m.astype(int),np.ones((3,3)),mode='nearest')>3;lb,k=nd.label(m,np.ones((3,3)))
    if k>1 and keep:
        z=nd.sum(m,lb,range(1,k+1));o=np.argsort(z)[::-1][:keep];m=np.isin(lb,o+1)
    ys,xs=np.nonzero(m);y0,y1,x0,x1=ys.min(),ys.max()+1,xs.min(),xs.max()+1
    return np.dstack([a,m*255.])[y0:y1,x0:x1],(int(x0),int(y0))
GR=(5,146,31)
# name: x0,y0,x1,y1 in tiles (the bottom ends right above the ground's black line), options
Q=dict(sign=(3,16,6.1,19.94,dict(kind='notgreen')),bush=(22.0,10.0,25.3,10.94,dict(T=172)),ball=(2.9,18.8,4.05,19.94,dict(T=140)),fern=(15.8,12.9,17.3,14.94,dict(T=170)),curl=(34.9,8.9,36,9.94,dict(T=170)),bones=(48.9,20.8,50.1,21.94,dict(T=170)),rock=(20,17.95,23,18.94,dict(T=170)),
    vine=(14.2,17.9,14.9,18.94,dict(kind='notgreen')),flowerA=(32,11,34,12.99,dict(kind='red',sides='tlrb')),flowerB=(62,20.0,64,22.0,dict(kind='red',sides='tlrb')),shell=(12.6,14.0,14.3,14.94,dict(kind='notgreen',keep=3)),patch=(71.6,12.05,73.4,13.6,dict(T=190,sides='b',lr=1)))
def flower(cx,cy,R=17):
    a=W[cy-R:cy+R,28+cx-R:28+cx+R];S=np.stack([np.rot90(f,k) for f in(a,a[:,::-1]) for k in range(4)]);m=np.median(S,0);return m
if __name__=='__main__':
    A={};o=Image.new('RGB',(1500,700),(200,60,200));d=ImageDraw.Draw(o);x=y=h=0
    for n,(a,b,c,e,k) in Q.items():
        X0,Y0,X1,Y1=int(round(28+a*16)),int(round(b*16)),int(round(28+c*16)),int(round(e*16));p,(ox,oy)=cut(W[Y0:Y1,X0:X1],**k);A[n]=(p,(X0-28+ox,Y0+oy));print(n,p.shape[:2],A[n][1])
        q=p.copy();q[...,:3]=fix(q[...,:3]);i=Image.fromarray(q.round().astype(np.uint8),'RGBA').resize((p.shape[1]*6,p.shape[0]*6),0)
        if x+i.size[0]>1500:x=0;y+=h+18;h=0
        o.paste(i,(x,y+14),i);d.text((x,y),n,fill='white');x+=i.size[0]+20;h=max(h,i.size[1])
    for n,(cx,cy) in dict(flowerA=(528,192),flowerB=(1008,336)).items():
        m=flower(cx,cy);p,(ox,oy)=cut(m,T=235 if n=='flowerA' else 215,sides='tlrb');A[n]=(p,(cx-17+ox,cy-17+oy));print(n,p.shape,ox,oy);q=p.copy();q[...,:3]=fix(q[...,:3]);i=Image.fromarray(q.round().astype(np.uint8),'RGBA').resize((p.shape[1]*8,p.shape[0]*8),0);o.paste(i,(750 if n=='flowerA' else 1100,330),i)
    pickle.dump(A,open('C:/mvr_video/work/pp/decor.pkl','wb'));o.save('C:/mvr_video/work/m.png')
