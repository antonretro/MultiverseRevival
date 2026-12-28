"""mm.py: Moonlit Maroon (TheLBcats) from the author's video. The level is made of the Odyssey style's own Desert and Sky tiles; only the moons,
the webs, the vines and the darkness are pictures (kit/mmart.py, kit/mmtrack.py). Notes: kit/mm_notes.md"""
import sys,os;sys.path[:0]=['C:/mvr_video/work/kit']
import numpy as np
from PIL import Image
from scipy import ndimage as nd
from kb import Area,rects,write
V='C:/mvr_video/yt/mm/';ART=V+'art/';G=121;LINE=145
def img(n):return np.asarray(Image.open(ART+n+'.png').convert('RGBA')).astype(np.float32)
MOON=[img('moon0'),img('moon1')];WEB=img('web');VINE=img('vine')
SMO=dict(GameTheme='SMO')
class Room(Area):
    def __init__(s,w,h,theme,name=None,**kw):
        super().__init__(np.zeros((h*16,w*16,3),np.float32),set(),theme=theme,name=name,pages=w//16,vpages=h//16,Theme=theme,**SMO,**kw);s.cells=set();s.front=[]
    def ground(s,*L):s.cells|=rects(*L)
    def cut(s,*L):s.cells-=rects(*L)
    def line(s,x,y0,y1):s.tile(LINE,*[(x,y) for y in range(y0,y1+1)])
    def semi_(s,x,y,w,h,sub=0,**k):s.mapobj(1021,x,y,Width=w,Height=h,SubType=sub,**k)
    def pic(s,n,p,x,y,front=False,**k):
        """x = middle, y = bottom, in pixels"""
        s.art(n,p);(s.front if front else s.ev).append(dict(Type=6040,X=float(x),Y=float(y),PixelArtID=n,Scale=k.pop('Scale',1),IsFront=front,**k))
    def moon(s,x,bottom,scale=1,delay=135):
        s.art('Moon0',MOON[0]);s.art('Moon1',MOON[1]);s.front.append(dict(Type=6044,X=float(x),Y=float(bottom),PixelArtID='Moon0,Moon1',Scale=scale,Delay=delay,IsFront=True))
    def web(s,x,y,flipx=False,flipy=False,scale=1):
        """x,y: the cell of its top left corner"""
        s.pic('Web',WEB,x*16+16*scale,y*16+32*scale,Scale=scale,FlipH=flipx,FlipV=flipy)
    def vine(s,x,y=2,long=False):
        s.pic('Vine',VINE,x*16+8,y*16+20)
    def lift(s,cx,row,n,kind=0,**k):s.obj(6003,cx*16,row*16+8,Length=n,BridgeType=kind,**k)
    def text(s,t,x,y,**k):s.ev.append(dict(Type=6009,X=float(x+8),Y=float(y+16),Text=t,**k))
    def dark(s,lit,alpha,x0=0,y0=0,blink=False,n='Dark',only=None):
        """black over the room except where lit; blink: the light goes out for a third of the time, as in the video"""
        H,W=lit.shape;cw,ch=160,128
        for y in range(0,H,ch):
            for x in range(0,W,cw):
                l=lit[y:y+ch,x:x+cw];p=np.zeros((*l.shape,4),np.float32);p[...,3]=np.where(l,0,round(alpha*255));q=np.zeros_like(p);q[...,3]=round(alpha*255)
                if only is not None:o=only[y:y+ch,x:x+cw];p[~o]=0;q[~o]=0
                if not p[...,3].any() and not blink:continue
                full=f'{n}_{l.shape[1]}_{l.shape[0]}' if only is None or only[y:y+ch,x:x+cw].all() else f'{n}all_{x//cw}_{y//ch}';hole=l.any() or (only is not None and not only[y:y+ch,x:x+cw].all());X,Y=float(x0+x+l.shape[1]/2),float(y0+y+l.shape[0])
                if not hole:s.art(full,q);s.front.append(dict(Type=6044,X=X,Y=Y,PixelArtID=full,Scale=1,Delay=600,IsFront=True));continue
                a=f'{n}_{x//cw}_{y//ch}';s.art(a,p)
                if blink:s.art(full,q);s.front.append(dict(Type=6044,X=X,Y=Y,PixelArtID=f'{a},{a},{full}',Scale=1,Delay=135,IsFront=True))
                else:s.front.append(dict(Type=6044,X=X,Y=Y,PixelArtID=a,Scale=1,Delay=600,IsFront=True))
    def sky(s,n):
        f=ART+n+'_sky.png'
        if not os.path.exists(f):return
        A=np.asarray(Image.open(f)).astype(np.float32);L=[]
        for y in range(0,A.shape[0],128):
            for x in range(0,416,160):
                p=A[y:y+128,x:x+160]
                if p[...,3].any():q=f'Sky_{x//160}_{y//128}';s.art(q,p);L.append(dict(Type=6040,X=float(x+p.shape[1]/2),Y=float(y+p.shape[0]),PixelArtID=q,Scale=1,IsFront=False))
        s.ev=L+s.ev
    def done(s):
        s.tile(G,*[c for c in s.cells if c not in s.tiles]);s.ev=s.ev+s.front;return s
def light(n,ox,w,floor=48):
    """where the light falls, out of the video: every row of every spot from its first to its last lit dot"""
    M=np.load(V+n+'.npz')['M'][:,ox:ox+w,0];m=nd.binary_closing(np.pad(M>floor,8),np.ones((5,5)))[8:-8,8:-8];l,k=nd.label(m);o=np.zeros_like(m)
    for i,sl in enumerate(nd.find_objects(l),1):
        c=l[sl]==i
        if c.sum()<400:continue
        for y in range(c.shape[0]):
            xs=np.flatnonzero(c[y])
            if len(xs):o[sl[0].start+y,sl[1].start+xs[0]:sl[1].start+xs[-1]+1]=1
    r=np.zeros((256,w),bool);r[:240,:o.shape[1]]=o;r[240:]=r[239];return r

def title():
    a=Room(32,16,'Desert');a.solid|=rects((26,0,31,15));a.ground((0,12,2,15),(6,12,8,15),(11,12,13,15),(20,12,22,15),(25,12,25,15),(4,13,8,15),(11,13,15,15),(18,13,22,15),(0,14,25,15))
    a.ground((0,0,0,11),(25,0,25,11),(4,11,4,12),(6,10,6,11),(8,11,8,11),(11,11,11,11),(13,9,13,11),(15,10,15,12),(18,11,18,12),(20,10,20,11),(22,11,22,11));a.cut((23,13,24,15))
    a.web(1,10);a.web(9,12);a.web(23,11,True);a.web(23,0,True,True)
    a.text('Moonlit',64,32,Scale=5,Color=0xF83810,Shadow=True);a.text('Maroon',64,72,Scale=5,Color=0xF83810,Shadow=True)
    a.text('Created by:',64,121,Scale=1,Color=0xFFFFFF,Shadow=True);a.text('TheLBcats',160,121,Scale=1,Color=0xF8E030,Shadow=True)
    a.art('Moon0',MOON[0]);a.obj(6052,328,160,PixelArtID='Moon0',Message='Please! Stop the\\nEvil Moon!\\n\\nHe Looks Identical\\nLooking To Me!')
    a.obj(6022,24*16,12*16-14,SignDirection=2)
    a.mapobj(1001,23,13,Direction=1,Length=3,PipeType=4,StageName='Sub1',ExitIndex=1,Color=3);return a.done()

def cave1():
    a=Room(96,16,'Desert','Sub1');a.semi_(1,0,94,16,1,IsBodyPartOnly=True)
    a.ground((0,0,95,1),(0,0,0,15),(3,12,9,15),(10,13,11,15),(12,8,18,10),(12,11,17,15),(28,8,34,11),(28,12,29,15),(33,12,34,15),(44,8,50,11),(44,12,45,15),(49,12,50,15),(60,8,66,15),(95,0,95,15))
    for x in(5,22,38,54):a.semi_(x,1,3,11 if x==5 else 15)
    for x in(14,30,46,62,73,80,87):a.semi_(x,1,3,7)
    P=[(6,9,11),(13,6,7),(15,5,7),(17,7,7),(29,7,7),(31,5,7),(33,6,7),(45,6,7),(47,5,7),(49,7,7),(61,7,7),(63,5,7),(65,6,7)];a.ground(*[(x,y,x,Y) for x,y,Y in P])
    for x0,x1,p in((67,69,68),(72,76,74),(79,83,81),(86,90,88),(92,94,93)):a.ground((x0,8,x1,8),(p,9,p,15))
    for x,y in((4,10),(8,10),(21,9),(25,9),(37,9),(41,9),(53,13),(57,13)):a.ground((x,y,x,y));a.line(x,2,y-1)
    a.lift(23.5,9,5);a.lift(39.5,9,5);a.lift(55.5,8,5);a.lift(55.5,13,5)
    a.tile(1,(5,5),(7,5));a.tile(2,(6,5));a.item(2002,(6,5));a.item(2001,(15,3),(22,7),(23,7),(24,7),(31,3),(38,7),(39,7),(40,7),(47,3),(63,3),(74,5),(81,5),(88,5));a.item(2037,(55,11))
    a.web(1,2,False,True);a.web(10,11,True);a.web(66,6);a.web(72,9,True,True);a.web(89,9,False,True)
    for x in(9,12,20,27,29,35,44,52,66,69,77,79,84):a.vine(x)
    for x,b,s in((6.5,44,1),(15.5,236,1),(23.5,56,2),(31.5,236,1),(39.5,56,2),(47.5,236,1),(60.5,44,1),(74.5,44,1),(81.5,44,1),(88.5,44,1)):a.moon(x*16,b,s)
    a.text('Darkness\\nLevel 90',16,64,Scale=1,Color=0xA0A0A0)
    a.mapobj(1001,1,13,Direction=1,Length=3,UseAsExitIndex=1,PipeType=6,StageName='');a.obj(6022,92.2*16,7*16+16,SignDirection=0)
    a.cut((92,8,94,8),(93,9,93,15));a.ground((91,10,94,15));a.cut((93,8,94,15));a.mapobj(1001,93,9,Direction=1,Length=7,PipeType=4,StageName='Sub2',ExitIndex=1)
    a.dark(light('B',2,1536),.9);return a.done()

def cave2():
    a=Room(128,16,'Desert','Sub2');a.semi_(0,0,128,16,1,IsBodyPartOnly=True);o=38
    # the moon room with the checkpoint
    a.ground((0,0,31,1),(0,2,1,5),(24,2,25,5),(2,13,23,15),(26,0,30,15));a.moon(13*16,111,4);a.moon(5.6*16,62,2);a.moon(20.6*16,62,2)
    a.mapobj(1001,0,10,Direction=1,Length=6,UseAsExitIndex=1,PipeType=6,StageName='');a.mapobj(1001,24,10,Direction=1,Length=6,PipeType=2,StageName='',ExitIndex=2)
    a.web(2,2,False,True,2);a.web(20,2,True,True,2);a.web(2,11);a.web(22,11,True)
    for x in(7,9,19):a.vine(x)
    for x,t in((5,2028),(20,2002)):
        for y in(5,9):a.tile(1,(x-1,y),(x+1,y));a.tile(2,(x,y))
        a.line(x,4,4);a.line(x,6,8);a.item(t,(x,5));a.item(2001 if x==5 else 2003,(x,9))
    a.obj(6018,13*16,13*16);L=np.zeros((256,1536),bool);L[:,:416]=light('C',2,416)
    a.dark(L[:,:416],.9,n='Dim')
    # the second cave
    C=lambda *R:a.ground(*[(x0+o,y0,x1+o,y1) for x0,y0,x1,y1 in R])
    C((-7,0,88,1),(-6,0,-6,15),(-3,10,2,10),(1,13,11,13),(3,14,3,15),(6,14,6,15),(9,14,9,15),(10,10,16,10),(13,11,13,15),(58,10,76,10),(61,11,61,15),(67,11,67,15),(73,11,73,15),(82,0,89,15),(-5,14,0,15))
    for x in(19,27,35,43,51):C((x,10,x+4,10),(x,14,x+4,15))
    C((57,12,57,12))      # ours: a step up out of the lower way, or the jump is too high
    for x,h in((5,12),(12,9),(20,13),(28,13),(36,13),(44,13),(52,13),(60,9),(66,9),(72,9),(24,9),(32,9),(40,9),(48,9),(-2,9)):a.semi_(x+o,1,3,h)
    for x in(2,10,16,58,64,70,76):C((x,4,x,4));a.line(x+o,2,3)
    for x in(11,15,59,63,65,69,71,75):a.line(x+o,11,15)
    a.line(78+o,2,9)
    for x in(21,29,37,45,53):a.tile(138,(x+o,10))
    a.tile(136,(21+o,9),*[(x+o,9) for x in(28,29,30,44,45,46)],*[(x+o,y) for x in(37,53) for y in(7,8,9)])
    a.item(2001,(13+o,7),(53+o,5));a.item(2038,(21+o,12));a.item(2002,(6+o,11));a.web(16+o,11,False,True);a.tile(2,(6+o,10));a.item(2002,(6+o,10))
    for x,s in((6.5,1),(13.5,2),(21.5,1),(29.5,2),(37.5,2),(45.5,2),(53.5,2),(61.5,1),(67.5,1),(73.5,1)):a.moon((x+o)*16,56 if s==2 else 44,s)
    for ang in(0,180):a.en.append(dict(Type=3056,X=(6.5+o)*16,Y=7.5*16,Length=3,Speed=1.5,InitialAngle=ang,MoveMode=0))
    for i,x in enumerate((61.5,67.5,73.5)):a.en.append(dict(Type=3056,X=(x+o)*16,Y=4.5*16,Length=4,Speed=1.0,InitialAngle=90+i*60,MoveMode=1))
    a.text('Darkness\\nLevel 98',(o-4)*16,64,Scale=1,Color=0x808080)
    a.mapobj(1001,o-5,12,Direction=1,Length=4,UseAsExitIndex=2,PipeType=6,StageName='');a.mapobj(1001,o+80,8,Direction=1,Length=8,PipeType=4,StageName='Sub3',ExitIndex=1)
    d=light('D',8,83*16);D=np.zeros((256,97*16),bool);D[:,7*16:7*16+d.shape[1]]=d;D[:,:(5+7)*16-8]=False
    for x0,x1 in((20,23),(28,31),(36,39),(44,47),(52,55)):D[7*16+8:10*16+4,(x0+7)*16+4:(x1+7)*16-4]=True      # the video's death blocks are dark there: the light itself has no gap
    a.dark(D[:,:96*16],.98,x0=(o-7)*16,blink=True);return a.done()

R0=37                     # row of the tower's "0" (kit/mm_notes.md)
def tower():
    a=Room(32,80,'Sky','Sub3');r=R0;Gd=lambda *R:a.ground(*[(x0,y0+r,x1,y1+r) for x0,y0,x1,y1 in R]);both=lambda *R:Gd(*R,*[(25-x1,y0,25-x0,y1) for x0,y0,x1,y1 in R])
    a.solid|=rects((26,0,31,79));a.semi_(4,r-2,18,43,0,IsBodyPartOnly=True)
    Gd((2,40,23,42));a.cut((8,41+r,9,42+r),(17,41+r,17,42+r));a.cut((16,41+r,16,42+r))
    both((2,6,3,39),(2,-12,3,-6),(2,-3,3,3),(4,32,5,35),(4,14,9,15),(4,16,5,20),(4,6,11,7),(0,6,1,6),(4,-3,12,-3),(4,-12,5,-11),(4,-10,4,-8),(4,-7,5,-6),(2,-15,3,-15),(0,-17,1,-15),(1,-14,2,-13),(4,-15,7,-15),(8,-15,8,-8),(3,-21,12,-20))
    a.cut((9,r-21,9,r-21),(16,r-21,16,r-21));a.item(2002,(9,r-21),(16,r-21))
    a.tile(178,*[(x,y+r) for x in(2,23) for y in(4,5,-5,-4)],(12,6+r),(13,6+r));both((3,3,3,3));a.tile(176,(4,9+r),(21,9+r))
    Gd((3,-29,22,-29));both((7,35,7,35),(7,28,7,28),(7,9,7,9),(7,1,8,1));Gd((11,28,14,29),(11,18,14,19))
    for cx,row,n in((13,10,3),(13,14,5),(13,24,5),(6,22,5),(20,22,5),(13,-15,8)):a.lift(cx,row+r,n)
    a.lift(13,-4+r,7,13,MoveDistance=152,MoveDuration=7)
    for x,y0,y1 in((11,15,17),(14,15,17),(11,20,27),(14,20,27),(12,11,13),(13,11,13),(7,16,21),(18,16,21),(4,-14,-13),(21,-14,-13),(4,-5,-4),(21,-5,-4),(8,-7,-4),(17,-7,-4),(3,-28,-22),(22,-28,-22),(0,7,41),(25,7,41),(0,-14,5),(25,-14,5)):a.line(x,y0+r,y1+r)
    a.semi_(3,r-19,20,4,0,IsBodyPartOnly=True);a.mapobj(1026,4,r-15,Width=18,Height=12,IsBodyPartOnly=True)
    for x in(1,24):a.tile(102,*[(x,y+r) for y in(38,34,30,26,22,18,14,10,2,-2)])
    a.tile(102,(2,r-20),(23,r-20));a.tile(2,(6,18+r),(19,18+r));a.item(2003,(6,18+r));a.item(2028,(19,18+r))
    a.item(2001,*[(x,y+r) for x,y in((7,27),(18,27),(12,27),(13,27),(12,23),(13,23),(6,13),(7,13),(8,13),(17,13),(18,13),(19,13),(7,5),(8,5),(18,5),(19,5),(6,-4),(7,-4),(18,-4),(19,-4),(12,-5),(13,-5),(5,-9),(20,-9),(7,34),(18,34))]);a.item(2037,(5,38+r),(20,38+r))
    y=lambda k:(k+r)*16
    for x,b in((4,y(35)+8),(22,y(35)+8),(13,y(30)-4),(13,y(20)-4),(4,y(20)+8),(22,y(20)+8),(7.5,y(8)-4),(18.5,y(8)-4),(7.5,y(16)-4),(18.5,y(16)-4),(3.6,y(-8)+4),(22.4,y(-8)+4),(6.5,y(-19)-4),(13,y(-19)-4),(19.5,y(-19)-4),(13,y(0)-4)):a.moon(x*16,b)
    a.moon(13*16,y(-8)-5,4)
    a.web(4,38+r);a.web(20,37+r-1,True,True);a.web(20,23+r,True,True);a.web(20,8+r,True,True);a.web(6,16+r,False,True)
    for i,(x,k) in enumerate(((7.5,35.5),(18.5,35.5),(7.5,28.5),(18.5,28.5),(7.5,9.5),(18.5,9.5),(8,1.5),(18,1.5))):a.en.append(dict(Type=3056,X=x*16,Y=(k+r)*16,Length=4,Speed=1.2 if i%2==0 else -1.2,InitialAngle=(200 if i%2==0 else -20),MoveMode=0))
    a.mapobj(1001,12,38+r,Direction=1,Length=2,UseAsExitIndex=1,PipeType=6,StageName='');a.obj(6018,18.5*16-88+80,40.0*16+r*16) if 0 else a.obj(6018,10*16,(40+r)*16)
    a.obj(6018,14.5*16,(r-15)*16);a.obj(6023,13*16,(r-21)*16,PairIndex=1,StageName='Sub4');a.text("Survive The\\nEvil Moon's\\nWrath",10.4*16,(r-26)*16+6,Scale=1,Color=0xFFFFFF,Shadow=True)
    # the dark: the inside of the tower and, weaker, the moon's room
    lit=np.zeros((80*16,416),bool);lum=lambda n:np.load(V+n+'.npz')['M'][:,2:416].mean(2)
    e1=lum('E1');e2=lum('E2');top=r*16+10-10
    def put(e,off,x0,x1,th):
        for yy in range(e.shape[0]):
            Y=yy+off
            if 0<=Y<lit.shape[0]:
                m=e[yy]>th;xs=np.flatnonzero(m[x0:x1]);lit[Y]=False
                if len(xs)>6:lit[Y,x0+xs[0]:x0+xs[-1]+1]=True
    put(e1,r*16-10,176,240,105);put(e2,r*16-10-437,176,240,105)
    lit=nd.binary_opening(nd.binary_closing(lit,np.ones((9,9))),np.ones((5,9)));Y,X=np.mgrid[:lit.shape[0],:416];cy=(r-11)*16+6
    lit[(Y<(r-3)*16)]=False;lit|=(X-206)**2+(Y-cy)**2<60**2
    ins=(X>=48)&(X<368);deep=ins&(Y>=(r-3)*16)&(Y<(r+40)*16);moon=ins&(Y>=(r-15)*16+8)&(Y<(r-3)*16)
    a.dark(lit,.84,n='Dark',only=deep);a.dark(lit,.35,n='Dusk',only=moon);a.kw['Environment']=0;a.vine(5,r-28);a.vine(8,r-28);a.vine(19,r-28);a.sky('mm3');return a.done()

def boss():
    a=Room(32,16,'Sky','Sub4');a.solid|=rects((26,0,31,15));a.ground((0,0,25,0),(0,0,0,15),(25,0,25,15),(0,13,25,13),(7,12,18,12),(0,15,25,15));a.cut((3,0,6,0),(19,0,22,0))
    a.semi_(1,1,2,12,0,IsBodyPartOnly=True);a.semi_(7,1,12,12,0,IsBodyPartOnly=True);a.semi_(23,1,2,12,0,IsBodyPartOnly=True);a.vine(3,0);a.vine(6,0);a.vine(19,0)
    for x in(80,336):a.en.append(dict(Type=3045,X=float(x),Y=16.0,Direction=0,Length=12));0
    for s in(1,-1):a.en.append(dict(Type=3056,X=208.0,Y=44.0,Length=10,Speed=1.0*s,InitialAngle=90+80*s,MoveMode=1))
    a.text('DANGER'+' '*26+'DANGER',56,144,Scale=1,Color=0xF8F800);a.moon(208,88,2,60);a.text('SURVIVE',180,96,Scale=1,Color=0xFFFFFF,Shadow=True)
    # under the floor: a shell between one-way walls breaks a brick at every bounce; at the end it takes the key coin, and the key opens the door
    a.tile(1,*[(x,14) for x in range(4,24)])
    for x in range(2,24,4):a.obj(6025,x*16,16*16,Direction=0)
    D=('00100 01100 00100 00100 00100 00100 01110','01110 10001 00001 00110 01000 10000 11111','01110 10001 00001 00110 00001 10001 01110','00010 00110 01010 10010 11111 00010 00010','11111 10000 11110 00001 00001 10001 01110','00110 01000 10000 11110 10001 10001 01110','11111 00001 00010 00100 01000 01000 01000','01110 10001 10001 01110 10001 10001 01110','01110 10001 10001 01111 00001 00010 01100')
    for i,d in enumerate(D):
        m=np.kron(np.array([[int(c) for c in w] for w in d.split()]),np.ones((2,2)));p=np.zeros((14,10,4),np.float32);p[m>0]=(224,0,24,255);a.pic(f'Num{i+1}',p,((4,7,8,11,12,15,16,19,20)[i]+.5)*16,239)      # beside the gates, as they would hide a digit
    a.item(2024,(24,14));a.obj(6035,16,14*16,GenerateType=57,EnemyType=-1,Interval=1,Chance=100,MaxCount=1,Range=0,GeneratePosition=0)      # a Buzzy Beetle's shell, already sliding
    a.obj(6023,10*16,12*16,PairIndex=1,StageName='Sub3');a.obj(6023,16*16,12*16,PairIndex=2,Locked=True,IsEndOfStage=True,StageName='')
    a.item(2001,*[(x,y) for x in(4,5,20,21) for y in(11,12)])
    b=np.load('C:/mvr_video/yt/mm/f.npy',mmap_mode='r');m=np.percentile(np.stack([np.asarray(b[i])[:,2:].mean(2) for i in range(40,235,5)]),85,axis=0)
    lit=np.zeros((256,416),bool);Y,X=np.mgrid[:256,:416];lit|=(X-208)**2+(Y-68)**2<59**2;lit|=(X-208)**2+(Y-161)**2<30**2;lit|=(abs(X-208)<9+abs(Y-131)*.6)&(Y>118)&(Y<146);lit|=(X-256)**2+(Y-176)**2<15**2
    for c in(80,336):lit|=(abs(X-c)<32)&(Y<208);lit|=(abs(X-c)<36)&(Y>76)&(Y<208)
    a.dark(lit,.88,blink=True,only=(X>=16)&(X<400)&(Y>=8)&(Y<208));a.obj(6039,208,0);a.sky('mm4');return a.done()

if __name__=='__main__':
    A=[title(),cave1(),cave2(),tower(),boss()]
    S=[(2*16,12*16),(2*16,13*16),(1*16,10*16),(13*16,(38+R0)*16),(10*16,12*16)]
    for i,b in enumerate(A):write('mm%d'%i,'test',[b],[S[i]],out='C:/mvr_video/work/mm%d.sfmb_map'%i)      # every area alone, for pictures
    for i in(3,4):          # only the tiles: mmsky.py looks there for open sky
        b=[tower,boss][i-3]();b.ev=[];b.en=[];b.tiles={c:t for c,t in b.tiles.items() if t!=1};write('mm%ds'%i,'test',[b],[S[i]],out='C:/mvr_video/work/mm%ds.sfmb_map'%i)
    A=[title(),cave1(),cave2(),tower(),boss()]
    write('Moonlit Maroon (recreation)',"TheLBcats (recreated from the author's own video)",A,S,time=500)
