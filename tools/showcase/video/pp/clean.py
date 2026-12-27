"""clean.py: the pieces without the mountains behind them -> pp/pieces.pkl (a pixel in one of the backdrop's flat colours that hangs together goes)"""
import numpy as np,pickle
from PIL import Image
from scipy import ndimage as nd
R=np.load('pp/reb.npz')['R'];X,Y=32,48
BG=np.array([[21,46,72],[216,228,232],[167,183,193],[188,200,208],[120,120,157],[77,77,107],[46,44,68]],float)
def cut(x,y,w,h):return R[y:y+h,x:x+w].copy()
def isbg(p,t=15,n=None):return (np.abs(p[...,None,:]-BG[:n]).max(3)<t).any(2)
def free(x,y,w,h,big=9,t=15,rim=True,n=None,pad=2):
    q=cut(x-pad,y-pad,w+2*pad,h+2*pad);b=isbg(q,t,n);lb,k=nd.label(b);o=np.zeros_like(b);R0=set(lb[0])|set(lb[-1])|set(lb[:,0])|set(lb[:,-1])
    for i in range(1,k+1):
        c=lb==i
        if (rim and i in R0 and c.sum()>3) or c.sum()>big:o|=c
    m=~o;lb,k=nd.label(m,np.ones((3,3)))
    for i in range(1,k+1):
        if (lb==i).sum()<6:m[lb==i]=False
    m=m[pad:pad+h,pad:pad+w];return np.dstack([q[pad:pad+h,pad:pad+w],m*255.])
G={};yy,xx=np.mgrid[:32,:96]
for i in(1,2):
    f=cut(X+96,Y+32*(i-1),32,32);G[f'f{i}']=np.dstack([f,np.full((32,32),255.)]);g=free(X,Y+32*(i-1),96,32,big=5,rim=False,pad=0);m=g[...,3]>127
    p=np.where(m[...,None],g[...,:3],f[yy%32,xx%32]);G[f'g{i}']=np.dstack([p,np.full((32,96),255.)])
G['f3']=np.dstack([cut(X+96,Y+64,32,32),np.full((32,32),255.)]);G['semi']=free(X+128,Y,48,32);G['rockend']=free(X+128,Y+64,48,32);G['rock']=np.dstack([cut(X+128,Y+96,32,32),np.full((32,32),255.)])
G['cane']=free(X,Y+64,48,16,t=22);G['snow']=free(X,Y+80,48,16);G['burr']=free(X+48,Y+80,16,16);G['tree']=free(X+64,Y+64,32,48);G['arrow']=free(X+96,Y+96,16,16);G['corner']=free(X+112,Y+96,16,16)
d=cut(X,Y+112,128,16);G['dots']=np.dstack([d,(d.min(2)>150)*255.]);d=cut(X+176,Y+64,32,32);G['flakes']=np.dstack([d,(d.min(2)>132)*255.])
G['green']=free(X+208,Y+16,32,48,big=20);G['red']=free(X+208,Y+64,32,32,big=20);G['goomba1']=free(268,56,24,24);G['goomba2']=free(292,56,24,24)
def flood(x,y,w,h,ok,pad=3):
    """what can be reached from outside over `ok` pixels goes"""
    q=cut(x-pad,y-pad,w+2*pad,h+2*pad);b=ok(q);lb,k=nd.label(b);o=np.zeros_like(b)
    for i in(set(lb[0])|set(lb[-1])|set(lb[:,0])|set(lb[:,-1]))-{0}:o|=lb==i
    m=nd.binary_opening(~o,np.ones((2,2)));lb,k=nd.label(m,np.ones((3,3)));sz=nd.sum(m,lb,range(1,k+1));m=lb==1+int(np.argmax(sz));m&=~o
    return np.dstack([q[pad:pad+h,pad:pad+w],m[pad:pad+h,pad:pad+w]*255.])
near=lambda p:isbg(p,32)|((np.ptp(p,2)<46)&(p.sum(2)>150)&(p.sum(2)<395)&(p[...,2]-p[...,0]<42))
def thin(n,x,y,w,h):
    q=free(x,y,w,h);m=np.pad(q[...,3]>127,2);k=nd.binary_dilation(nd.binary_opening(m,np.ones((2,2))),nd.generate_binary_structure(2,1))&m;lb,c=nd.label(k,np.ones((3,3)));z=nd.sum(k,lb,range(1,c+1))
    k=np.isin(lb,1+np.nonzero(z>=20)[0]);q[...,3]=k[2:-2,2:-2]*255.;G[n]=q
thin('tree',X+64,Y+64,32,48);thin('snow',X,Y+80,48,16);thin('burr',X+48,Y+80,16,16);thin('arrow',X+96,Y+96,16,16)
top=cut(X+64,Y+64,32,8);k=(top.sum(2)<110);G['tree'][:8,:,3]=np.maximum(G['tree'][:8,:,3],k*255.)
for n,y in(('green',Y+32),('red',Y+64)):yy,xx=np.mgrid[:32,:32];G[n]=np.dstack([cut(X+208,y,32,32),((yy-15.5)**2+(xx-15.5)**2<=15.9**2)*255.])
g=cut(X+208,Y+16,32,16);G['hook']=np.dstack([g,((g.sum(2)<60)&(np.abs(np.arange(32)-15.5)<7))*255.])
for n,(x,y) in dict(semi=(X+128,Y),rockend=(X+128,Y+64)).items():
    q=cut(x,y,48,32);k=q.sum(2)<45;k[:, :1]=False;m=np.zeros((32,48),bool)
    for r in range(32):
        i=np.nonzero(k[r])[0]
        if len(i):m[r,i[0]:i[-1]+1]=True
        elif r and n=='rockend':m[r]=m[r-1]
    if n=='semi':m[:10]|=G[n][:10,:,3]>127
    if n=='rockend':m[30:]=k[30:]|(m[30:]&(np.cumsum(k[:,:],0)[30:]==np.cumsum(k,0)[29]) & False)
    G[n]=np.dstack([q,m*255.])
pickle.dump(G,open('pp/pieces.pkl','wb'));o=Image.new('RGBA',(1500,900),(90,150,90,255));px=py=8;row=0
for n,p in G.items():
    q=Image.fromarray(np.clip(p,0,255).astype(np.uint8)).resize((p.shape[1]*5,p.shape[0]*5),0)
    if px+q.width>1490:px=8;py+=row+10;row=0
    o.paste(q,(px,py),q);px+=q.width+12;row=max(row,q.height)
o.convert('RGB').save('pp/pieces.png')
