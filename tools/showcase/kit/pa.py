"""A Pane in the Glass: glass blocks, glass pokeys with harmless rings, candle walkers"""
import sys;sys.path.insert(0,'C:/mvr_video/work/kit')
from kb import *
from scipy import ndimage as nd
F=np.load(R+'pa/f.npy',mmap_mode='r');M=np.load(R+'pa/map.npy')[...,:3].astype(np.float32);W=rects
A,NO=load('pa/map.npy',3,2,128,15)
glass=W((11,0,13,0),(14,0,16,2),(30,0,33,0),(46,1,48,4),(1,1,2,2),(2,7,5,10),(6,8,8,10),(15,10,18,14),(19,8,20,14),(28,8,30,14),(31,11,37,14),(46,10,48,11),(53,6,56,7),(53,8,54,11),(55,8,56,14),(68,8,70,14),(81,4,83,11),(84,9,85,11),(95,0,98,1),(99,0,101,0),(92,9,96,10),(93,11,95,14),(106,7,110,10),(112,14,115,14))
ground=W((1,11,13,14),(21,9,27,14),(38,9,40,14),(41,12,53,14),(59,9,65,14),(73,12,81,14),(83,12,90,14),(98,13,101,14),(105,11,109,14),(118,12,127,14))
walls=W((0,0,0,14),(1,0,10,0),(17,0,29,1),(34,0,45,2),(46,0,52,0),(53,0,55,0),(1,5,1,10),(14,11,14,14),(41,8,41,11),(54,12,54,14),(69,0,73,0),(83,0,89,0),(87,1,87,5),(88,1,89,5),(72,12,72,14),(91,12,91,14),(105,4,105,10),(110,11,110,14),(116,14,116,14))
solid=glass|ground|walls;semi=W((61,5,63,5),(75,8,77,8),(101,6,104,6),(115,8,117,8))
pane=W((84,6,88,6));coin=W((23,7,25,7),(43,8,44,8),(50,8,51,8),(61,7,63,7),(75,10,77,10),(85,7,87,8),(87,11,89,11),(93,8,95,8),(102,2,103,2));q={(24,5),(62,1),(86,3)};br=W((22,5,23,5),(25,5,26,5))
def put(d,s):A[d[1]*16:d[1]*16+16,d[0]*16:d[0]*16+16]=A[s[1]*16:s[1]*16+16,s[0]*16:s[0]*16+16]
def cutc(i,cx,cy,r=8.6,ring=False):
    """a round piece: found by its outline, centre given on the screen"""
    a=np.asarray(F[i])[cy-9:cy+9,cx-9:cx+9].astype(np.float32);return a
def seg(i,x0,y0,x1,y1,keep):
    a=np.asarray(F[i])[y0:y1,x0:x1].astype(np.float32);m=keep(a[...,0],a[...,1],a[...,2]);m=nd.binary_closing(np.pad(m,3),np.ones((2,2)))[3:-3,3:-3];ys,xs=np.nonzero(m);return np.dstack([a,m*255.])[ys.min():ys.max()+1,xs.min():xs.max()+1]
def solidfill(p):
    m=nd.binary_fill_holes(p[...,3]>0);p=p.copy();p[...,3]=m*255.;return p
white=lambda r,g,b:(r>170)&(g>165)&(b>150)
def plain(i,x0,y0,x1,y1,fill,thr=70):
    """a piece in front of one flat colour (the corner pixel's)"""
    a=np.asarray(F[i])[y0:y1,x0:x1].astype(np.float32);bg=np.median(a.reshape(-1,3),0) if not fill else a[0,0];m=np.abs(a-bg).sum(2)>thr;lb,n=nd.label(m,np.ones((3,3)));k=nd.sum(m,lb,range(1,n+1));m=np.isin(lb,1+np.nonzero(k>=6)[0]);m=nd.binary_fill_holes(m) if fill else m;ys,xs=np.nonzero(m);return np.dstack([a,m*255.])[ys.min():ys.max()+1,xs.min():xs.max()+1]
HEAD=plain(440,111,46,131,64,True);SPK=plain(440,112,64,131,81,False);SPK[...,3]=np.where(np.abs(SPK[...,:3]-[94,34,77]).sum(2)<45,0,SPK[...,3]);RING=plain(602,273,80,291,96,False)
WHEAD=solidfill(seg(602,335,141,356,160,lambda r,g,b:white(r,g,b)|((r+g+b)<90)));WBALL=solidfill(seg(602,337,161,358,176,white))
_c=np.asarray(F[332])[165:200,134:158].astype(np.float32);r,g,b=_c[...,0],_c[...,1],_c[...,2];m=((r>150)&(g>110))|((r>190)&(g>60)&(b<130))|((r>150)&(b>60)&(g<75)&(b<115));m=nd.binary_fill_holes(nd.binary_closing(np.pad(m,3),np.ones((3,3)))[3:-3,3:-3]);m[31:]=0;ys,xs=np.nonzero(m);m[ys.min()+27:]=0;ys,xs=np.nonzero(m);CANDLE=np.dstack([_c,m*255.])[ys.min():ys.max()+1,xs.min():xs.max()+1]
PANE=np.asarray(F[494])[96:112,215:231].astype(np.float32)
def build():
    global A
    for x,y in ground:
        if x<118 and y>=(12 if x<14 else 10 if x<28 else 99):put((x,y),(4+x%2,11+0*y) if False else ((10+x%2,12) if x<14 else (23+x%2,11)))
    for y in(12,13):put((0,y),(0,9+y%2))
    for x0,x1 in((15,18),(19,20)):
        for x in range(x0,x1+1):s=31 if x==x0 else 37 if x==x1 else 33+x%2;put((x,13),(s,13));put((x,14),(28 if x==x0 else 37 if x==x1 else 33+x%2,14))
    put((28,13),(31,13));put((29,13),(33,13));put((30,13),(37,13))
    for x in range(117,128):
        for y in range(12,15):put((x,y),(74+(x-117)%6,y))
    put((14,13),(14,12));A[:,:4]=A[:,4:8];put((1,0),(6,0));put((2,0),(7,0))
    for x in(*range(15,21),28,29):A[224:230,x*16:x*16+16]=A[224:230,33*16:34*16]
    sky=(100,3)
    for x in range(109,128):
        for y in range(0,12):
            if (x,y) not in solid and (y<4 or x>=117):put((x,y),sky)
    for x in range(111,118):
        for y in range(4,14):
            if (x,y) not in solid|semi and x in(112,113):put((x,y),(100,5))
    for x,y in((1,1),(2,1),(1,2),(2,2)):put((x,y),((46 if x==1 else 48),(1 if y==1 else 4)))
    for x in range(3,5):put((x,0),(6,0));put((x,1),(7+x%2,1));put((x,2),(7+x%2,2))
    un={(x,y) for y in range(15) for x in range(118) if NO[y*16:y*16+16,x*16:x*16+16].mean()>.03 and not(x>=109 and y<4) and (x,y) not in ground|glass and y<12 and x>5}
    heal(A,(coin-W((85,7,87,8)))|q|br|un|W((16,7,17,9),(107,2,109,4)),bad=set(solid)|set(semi))
    a=Area(A,solid|{(x,-1) for x in range(128)},semi,theme='Glass',dy=1,Time=400,MaxHP=6,InitialHP=3,AbilityFlag=0x12b3);a.scenery();a.tile(2,*q);a.tile(1,*br);a.tile(64,*pane);a.item(2001,*coin)
    H=dict(AbleToFlip=False,CanBeEaten=False,OnHitFireBall=3,OnHitIceBall=2,OnHitBoomerang=3,OnHitShell=3,OnHitObject=3);T=dict(OnStomp=1,OnHitSpinJump=1,CanHurtPlayer=True)
    a.kind('GlassPokeyHead',[HEAD],Behavior=0,HitBoxWidth=14,HitBoxHeight=14,**T,**H);a.kind('GlassPokeySpikes',[SPK],Behavior=0,HitBoxWidth=14,HitBoxHeight=14,**T,**H);a.kind('GlassPokeyRing',[RING],Behavior=0,HitBoxWidth=12,HitBoxHeight=12,OnStomp=0,OnHitSpinJump=0,CanHurtPlayer=False,**H)
    a.kind('WhitePokeyHead',[WHEAD],Behavior=0,HitBoxWidth=14,HitBoxHeight=15,**T,**H);a.kind('WhitePokeyBall',[WBALL],Behavior=0,HitBoxWidth=14,HitBoxHeight=14,**T,**H)
    a.kind('CandleGuy',[CANDLE],Behavior=2,WalkStyle=1,WalkSpeed=0.4,HitBoxWidth=13,HitBoxHeight=24,CanBeEaten=False,OnStomp=1,OnHitSpinJump=1)
    k=dict(h='GlassPokeyHead',s='GlassPokeySpikes',o='GlassPokeyRing',w='WhitePokeyHead',b='WhitePokeyBall')
    for x,y,p in((35,11,'hssooos'),(60,9,'wbb'),(72,12,'hsossoos'),(87,12,'hso'),(91,12,'hos'),(99,13,'wbbbb'),(107,7,'hsoo'),(113,14,'wbbbb')):
        for n,c in enumerate(p[::-1]):a.enemy(k[c],x*16+8+(n%3-1)*1.5,(y-n)*16)
    for x,y in((11.5,11),(24,9),(44,12),(51,12)):a.enemy('CandleGuy',x*16+8,y*16)
    a.obj(6052,17*16,10*16,PixelArtID=a.art('GlassWizard',WIZ),Message="This glassy classy place features a bunch of glassworks, one of them being Glass Pokeys that have parts of them be harmless, it's the smaller spikeless balls.\n\nJust making sure you know so I don't have to make good visual designs.")
    a.obj(6018,79*16,12*16);a.mapobj(1003,9,10);a.obj(6032,120*16,12*16,NpcType=0,Message='This is a rebuild of A Pane in the Glass, made from a video. The end of the stage was never shown.');a.obj(6029,125*16,12*16);return a
w=A[123:160,256:276].copy();r,g,b=w[...,0],w[...,1],w[...,2];m=((r>140)&(g>85))|((b>r+20)&(b>65))|((r>130)&(b<60));m=nd.binary_closing(np.pad(m,3),np.ones((3,3)))[3:-3,3:-3];lb,n=nd.label(m,np.ones((3,3)));k=nd.sum(m,lb,range(1,n+1));m=nd.binary_fill_holes(lb==1+int(np.argmax(k)));ys,xs=np.nonzero(m);WIZ=np.dstack([w,m*255.])[ys.min():ys.max()+1,xs.min():xs.max()+1]
BR,QB=A[80:96,22*16:23*16].copy(),A[80:96,24*16:25*16].copy()
if __name__=='__main__':
    o=Image.new('RGB',(1200,300),(60,120,60));x=0
    for p in(HEAD,SPK,RING,WHEAD,WBALL,CANDLE,WIZ,PANE):i=Image.fromarray(p.clip(0,255).astype(np.uint8)).resize((p.shape[1]*6,p.shape[0]*6),0);o.paste(i,(x,0),i if p.shape[2]==4 else None);x+=i.width+20
    o.save(R+'pa3.png');theme('Glass',tuple(int(v) for v in np.median(A[3*16:4*16,100*16:101*16].reshape(-1,3),0)),tiles={64:PANE,1:BR,2:QB,160:QB,161:QB,162:QB,163:QB});a=build();write('A Pane in the Glass (recreation)',"SanS1m0n (recreated from neoarc's 2025 showcase)",[a],[(10*16,11*16-8)])
