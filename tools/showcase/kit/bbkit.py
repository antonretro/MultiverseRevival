"""bbkit.py: Boney Badlands' pieces, cut out of the video's maps (pixel exact), each with a small palette. `python bbkit.py` writes pieces.pkl and a picture of them"""
import sys;sys.path[:0]=['C:/mvr_video/work/kit']
import numpy as np,pickle
from PIL import Image,ImageDraw
from scipy import ndimage as nd
from crisp import crisp
Y='C:/mvr_video/yt/l3/';M={n:np.load(Y+n+'.npz')['m'] for n in('mA_1','mA_2','mA_3','mA_4','mB_5','mB_6','mB_7c')}
SKY=(226,221,184);OLIVE=(107,92,0)
def raw(m,x,y,w,h):return M[m][y:y+h,x:x+w].astype(np.uint8)
def solid(m,x,y,w,h):return np.dstack([raw(m,x,y,w,h),np.full((h,w),255,np.uint8)])
def near(p,c,t):return np.abs(p.astype(int)-np.array(c)).max(2)<t
def biggest(a,n=6):
    lb,k=nd.label(a,np.ones((3,3)));s=nd.sum(a,lb,range(1,k+1));return np.isin(lb,1+np.nonzero(s>=n)[0])
def key(m,x,y,w,h,c,t=30,extra=()):
    p=raw(m,x,y,w,h);b=near(p,c,t)
    for e in extra:b|=near(p,e,t)
    return np.dstack([p,biggest(~b)*np.uint8(255)])
def green(m,x,y,w,h,t=26):
    """a plant: green, or black touching green"""
    p=raw(m,x,y,w,h).astype(int);g=(p[...,1]>p[...,0]+t)&(p[...,1]>p[...,2]+t);d=p.max(2)<70;a=g|(d&nd.binary_dilation(g,np.ones((3,3))));return np.dstack([p.astype(np.uint8),biggest(a)*np.uint8(255)])
def grey(m,x,y,w,h,t=34):
    """a bone or a rock: hardly any colour, and its black rim"""
    p=raw(m,x,y,w,h).astype(int);s=p.max(2)-p.min(2);g=(s<t)&(p.max(2)>95);d=p.max(2)<75;a=g|(d&nd.binary_dilation(g,np.ones((3,3))));return np.dstack([p.astype(np.uint8),biggest(a,8)*np.uint8(255)])
def fill(p):p=p.copy();p[...,3]=nd.binary_fill_holes(np.pad(p[...,3]>0,1))[1:-1,1:-1]*np.uint8(255);return p
def yellow(a,b):
    a=a.copy();m=a[...,3]>0;n=b[...,3]>0;g=(a[...,1].astype(int)>a[...,0]+30)&m;y=(b[...,0].astype(int)>b[...,2]+40)&n;la=a[g][:,1].astype(float);Y=b[y];o=np.argsort(Y.sum(1).astype(int),kind='stable');r=np.searchsorted(np.sort(la),la,'left')/len(la);a[g,:3]=Y[o][(r*(len(o)-1)).astype(int),:3];return a
def pole():
    p=raw('mA_3',131,48,42,80).astype(int);a=(p[...,0]>p[...,2]+38)&(p[...,0]>p[...,1]+32);d=(p.max(2)<105)&(p[...,0]>p[...,1]+18);a=a|(d&nd.binary_dilation(a));q=np.dstack([p,a*255]).astype(float)
    e=[(np.abs(q[:-k]-q[k:]).mean(),k) for k in range(20,50)];k=min(e)[1];print('pole period',min(e));return np.dstack([p.astype(np.uint8),biggest(a,30)*np.uint8(255)])[4:4+k]
def make():
    G={}
    # ground: 16 px tiles
    A='mA_2';G['gT']=solid(A,96,96,16,16);G['gB']=solid(A,96,160,16,16);G['gL']=solid(A,256,112,16,16);G['gR']=solid(A,144,112,16,16);G['gM']=solid(A,112,144,16,16)
    G['gTL']=solid('mA_1',0,208,16,16);G['gTR']=solid('mA_3',224,160,16,16);G['gBR']=solid(A,144,160,16,16);G['gBL']=solid(A,256,160,16,16)
    G['gTl']=solid('mB_5',112,192,16,16);G['sand']=solid('mB_5',1008,64,16,16);G['log']=fill(key('mA_3',240,160,16,16,OLIVE,34))
    G['wall']=solid('mB_6',160,96+16,32,16)
    for n,m,x,y in(('b2','mA_3',0,48),('b2c','mB_6',160,64)):G[n]=solid(m,x,y,32,32)
    G['b4']=solid('mA_3',112,160,64,64);G['b4c']=solid('mB_6',208,144,64,64);G['b6c']=solid('mB_6',272,112,96,96);G['b8c']=solid('mB_6',368,80,128,128)
    G['stone3']=solid('mA_4',32,96,48,16);G['stone6']=solid('mA_2',160,160,96,16);G['stone6b']=solid('mA_4',224,128,96,16);G['stone3b']=solid('mA_4',336,208,48,16);G['stone1']=solid(A,64,192,16,16);G['gold1']=solid(A,64,176,16,16)
    G['lump']=solid('mB_6',160,16,16,16)
    # plants
    G['ball']=green('mA_1',56,176,18,16);G['ballc']=green('mA_4',96,80,16,16);G['cactL']=fill(green('mA_1',112,176,20,32));G['hangS']=green('mB_5',191,48,17,14);G['hangL']=green('mB_5',230,48,18,30)
    B=G['ballc'][...,3];q=np.zeros((16,16),bool);yy,xx=np.mgrid[:16,:16];q=((xx-7.5)/7.6)**2+((yy-7.5)/7.6)**2<1;G['ballY']=np.dstack([raw(A,160,112,16,16),q*np.uint8(255)])
    p=fill(key('mA_1',340,192,17,16,OLIVE,30));G['pot']=p;q=raw('mB_6',256,128,16,16).astype(int);a=(q[...,1]>=q[...,0]-25)&(q.max(2)>60);a|=(q.max(2)<60)&nd.binary_dilation(a);G['potc']=fill(np.dstack([q.astype(np.uint8),biggest(a,20)*np.uint8(255)]))
    G['crownS']=key('mB_5',127,128,34,16,SKY,34,((154,137,48),(186,170,99),(107,92,0),(82,70,0)));G['trunk']=key('mB_5',243,192,9,16,OLIVE,30);G['crownG']=key('mB_5',432,16,49,16,SKY,34);G['crownY']=key('mB_5',224,112,49,16,SKY,34);G['crownYs']=yellow(G['crownS'],G['crownY'])
    G['rock']=key('mA_1',137,192,12,16,OLIVE,30);G['dust']=fill(grey('mB_5',216,161,16,31,40))
    G['pole']=pole()
    # bones
    G['sb1']=grey('mB_5',1022,1,14,14);G['sb2']=grey('mB_5',1037,34,14,14)
    G['ribs']=grey('mA_2',160,0,16,16);G['skull']=grey('mA_2',272,112,28,32);G['hook']=grey('mA_2',288,144,16,16);G['chip']=grey('mA_2',19,128,14,16);G['bigC']=grey('mA_2',66,128,30,32);G['ribs2']=grey('mA_2',320,128,16,16);G['chip2']=grey('mA_2',96,128,14,16)
    G['bigRibs']=grey('mA_1',700,190,30,30);G['bigChip']=grey('mA_1',964,190,22,34);G['hookU']=grey('mA_1',972,174,16,16)
    G['bigSkull']=grey('mA_1',1296,192,52,48);G['ribsB']=grey('mB_6',328-8,0,16,16)
    G['rope']=np.dstack([raw(A,163,48,10,16),np.full((16,10),255,np.uint8)])
    for k,p in G.items():
        G[k]=crisp([p],20)[0] if p[...,3].any() else print('EMPTY',k) or p
    return G
if __name__=='__main__':
    G=make();pickle.dump(G,open(Y+'pieces.pkl','wb'));o=Image.new('RGB',(1500,1100),(70,90,150));d=ImageDraw.Draw(o);x=y=4;h=0
    for k,p in G.items():
        q=Image.fromarray(p).resize((p.shape[1]*4,p.shape[0]*4),0)
        if x+q.width>1490:x=4;y+=h+16;h=0
        o.paste(q,(x,y+10),q);d.text((x,y-2),k,fill='white');x+=max(q.width,30)+8;h=max(h,q.height)
    o.save(Y+'pieces.png')
