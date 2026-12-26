import sys;sys.path.insert(0,'C:/mvr_video/work/kit')
from kb import *
from scipy import ndimage as nd
F=np.load(R+'ee/f.npy',mmap_mode='r')
def pos(f):
    with np.load(R+f) as z:return dict(zip(z['i'].tolist(),[int(np.ravel(v)[0]) for v in z['x']]))
P1,P2=pos('ee/pos_32.npz'),pos('ee/pos_472.npz')
with np.load(R+'ee/bg.npz') as z:BG,S=z['bg'].astype(int),int(z['s'])
def grab(i,x0,y0,x1,y1,thr=62,ban=None,big=True):
    """cut whatever is not the hills out of a screen rectangle of frame i"""
    P,off=(P1,0) if i<465 else (P2,S);a=np.asarray(F[i])[y0:y1,x0:x1].astype(np.float32);b=BG[y0:y1,(np.arange(x0,x1)+int(round(P[i]*.5))+off)%512];d=np.abs(a-b).sum(2)>thr
    if ban is not None:d&=~ban(a)
    d=nd.binary_closing(np.pad(d,4),np.ones((3,3)))[4:-4,4:-4];d=nd.binary_fill_holes(d);lb,n=nd.label(d,np.ones((3,3)));k=nd.sum(d,lb,range(1,n+1));d=lb==1+int(np.argmax(k)) if big else d
    ys,xs=np.nonzero(d);return np.dstack([a,d*255.])[ys.min():ys.max()+1,xs.min():xs.max()+1]
if __name__=='__main__':
    G=[]
    for q in((60,88,0,130,34),(700,372,22,415,75),(700,350,0,395,32),(850,95,190,125,215),(250,228,118,276,162),(600,190,150,245,200),(850,250,212,285,242),(160,218,125,250,193),(154,218,125,250,193),(60,128,140,170,240),(60,382,136,412,161),(100,120,120,300,240)):
        try:G.append(grab(*q))
        except Exception as e:print(q,e)
    o=Image.new('RGB',(1600,420),(120,60,120));x=0
    for p in G[:-1]:i=Image.fromarray(p.clip(0,255).astype(np.uint8)).resize((p.shape[1]*3,p.shape[0]*3),0);o.paste(i,(x,0),i);ImageDraw.Draw(o).text((x,400),str(p.shape[:2]));x+=i.width+12
    o.save(R+'m.png')
