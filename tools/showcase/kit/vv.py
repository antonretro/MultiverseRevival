"""vv.py: Ventilation Venture (TheLBcats), rebuilt from the video "4 SMB3 Levels". Light rooms and their dark twin inside the vents, joined by doors at the same places.
Fire gates = the game's ON/OFF blocks drawn as fire; gliding bars = custom creatures; turning bars = Fire Bars. Pictures: vvart.py, layout: vvdata.py"""
import sys,os,json,shutil;sys.path[:0]=['C:/mvr_video/work/kit']
import numpy as np
from PIL import Image
from kb import Area,rects,write,SOLID
from vvdata import OPEN,VENT,WAY,two
A='C:/mvr_video/yt/vv/art/';S3='C:/Users/Anthony/Downloads/Multiverse Revival/Data/v7.25/Resources/GameThemes/SMB3/Sprite/';DZ='C:/mvr_video/dz/Resources/GameThemes/SMB3/';OUT='C:/mvr_video/out/SMB3/'
img=lambda n:np.asarray(Image.open(A+n+'.png').convert('RGBA')).astype(np.float32)
RGB=lambda n:img(n)[...,:3]
def ball():
    """the style's own fire bar ball"""
    I=np.asarray(Image.open(S3+'Bullet.png').convert('RGBA')).astype(np.float32);R=json.load(open(S3+'Bullet.sprite',encoding='utf-8-sig'))['Frames'][0]['Rect'];x0,y0,x1,y1=map(int,R.split());return I[y0:y1+1,x0:x1+1]
def bar(n,lying=False,gap=9):
    b=ball();h,w=b.shape[:2];P=np.zeros((gap*(n-1)+h,w,4),np.float32)
    for i in range(n):q=P[i*gap:i*gap+h];q[b[...,3]>0]=b[b[...,3]>0]
    return P.transpose(1,0,2) if lying else P
def themes():
    """SpaceStation / SpaceVents: the style's Underground with see-through ground, fire for the ON/OFF blocks and doors nobody sees (the vents are in the picture)"""
    T=np.asarray(Image.open(S3+'TileUnderground.png').convert('RGBA')).copy();cell=lambda i:(slice(i//16*16,i//16*16+16),slice(i%16*16,i%16*16+16))
    b=ball();f=np.zeros((16,16,4),np.uint8);y,x=(16-b.shape[0])//2,(16-b.shape[1])//2;f[y:y+b.shape[0],x:x+b.shape[1]]=b.astype(np.uint8);dim=f.copy();dim[...,:3]=dim[...,:3]//4
    T[cell(SOLID)]=0
    for i in(178,182):T[cell(i)]=f
    for i in(179,183):T[cell(i)]=0;T[cell(i)][7:9,7:9]=(90,30,30,255)
    M=np.asarray(Image.open(S3+'MapObjectUnderGround.png').convert('RGBA')).copy();R=json.load(open(S3+'MapObject.sprite',encoding='utf-8-sig'))['Frames'];x0,y0,x1,y1=map(int,R[57]['Rect'].split());M[y0:y1+1,x0:x1+1]=0;M[y1,x0]=(60,60,60,2)
    n='SpaceStationStage';th={k:'' for k in('BGM','BulletSprite','DisplayName','EffectSprite','EnemySprite','HelmetSprite','HudSprite','ItemSprite','LiquidSprite','MapObjectSprite','NPCSprite','PipeSprite','TileSprite','VehicleSprite','CrateSprite')}
    th.update(Name=n,DisplayName='Space Station (one stage)',Background='',BgColor=n,DisplayOrder=90,StageOnly=True,Environment=1,FixBumpyGroundContactPoints=True,Layers='',ItemSprite='ItemUnderground',EffectSprite='EffectUnderground',EnemySprite='EnemyUnderground',MapObjectSprite='MapObject'+n)
    j={"_credit":"Recovered from TheLBcats' video '4 SMB3 Levels' (tools/showcase).","GameThemeDefinitions":{"BgColorDefinition":[dict(Name=n,Color=0)],"ThemeDefinition":[th]}}
    for B in(DZ,OUT):
        os.makedirs(B+'Sprite',exist_ok=True);os.makedirs(B+'ThemeAddOns',exist_ok=True);Image.fromarray(T).save(B+f'Sprite/Tile{n}.png');Image.fromarray(M).save(B+f'Sprite/MapObject{n}.png');json.dump(j,open(B+f'ThemeAddOns/{n}.json','w'),indent=1)
HURT=dict(AbleToFlip=False,OnStomp=1,OnHitSpinJump=1,OnHitFireBall=3,OnHitShell=3,OnHitObject=3,OnHitIceBall=2,OnHitBoomerang=3,CanBeEaten=False)
class Room(Area):
    def __init__(s,P,solid,name,w,h):
        Q=np.zeros((h*16,w*16,3),np.float32);sol=rects((0,0,w-1,h-1))
        for p,op,x0 in P:Q[:p.shape[0],x0*16:x0*16+p.shape[1]]=p;sol-={(x0+x,y) for x,y in op}
        super().__init__(Q,sol,theme='SpaceStation',name=name,pages=w//16,GameTheme='SMB3',dy=1,AbilityFlag=0x2f3);s.front=[]
    def scenery(s,cw=160,ch=128):
        """already clean: straight into pictures; the last row is the unseen one"""
        H,W=s.A.shape[:2];L=[]
        for y in range(0,H,ch):
            for x in range(0,W,cw):
                p=s.A[y:y+ch,x:x+cw]
                if p.max()<1:continue
                n=s.art(f'Scenery_{x//cw}_{y//ch}',p);L.append(dict(Type=6040,X=float(x+p.shape[1]/2),Y=float(y+p.shape[0]),PixelArtID=n,Scale=1,IsFront=False))
        s.ev=L+s.ev
    def door(s,cx,floor,pair,to,**k):s.obj(6023,cx*16,floor*16,PairIndex=pair,StageName=to,**k)
    def cover(s,x,y,w,h):n=s.art(f'Cover_{x}_{y}',s.A[y*16:(y+h)*16,x*16:(x+w)*16].copy());s.ev.append(dict(Type=6040,X=x*16+w*8.,Y=(y+h)*16.,PixelArtID=n,Scale=1,IsFront=True))
    def rise(s,n,cx,a,b,speed):
        k=f'Rising Fire Bar {n}';p=bar(n);h,w=p.shape[:2];s.kind(k,[p],Behavior=3,FlyStyle=7,FlyAngle=90,FlyDistance=abs(b-a)*16.,FlySpeed=speed,HitBoxWidth=w-2,HitBoxHeight=h-4,**HURT);s.enemy(k,cx*16,b*16+h/2)
    def glide(s,n,lying,a,b,line,speed,t=0.):
        """a fire bar of n balls going to and fro with its middle between cells a and b; t: where it starts (0..1)"""
        """slides sideways, its middle from cell a to b, on the given row"""
        k=('Lying' if lying else 'Standing')+f' Fire Bar {n} {int(abs(b-a)*8)} {int(speed*100)}';p=bar(n,lying);h,w=p.shape[:2]
        if k not in s.tpl:s.kind(k,[p],Behavior=3,FlyStyle=7,FlyAngle=0,FlyDistance=abs(b-a)*16.,FlySpeed=speed,HitBoxWidth=max(6,w-2),HitBoxHeight=max(6,h-2),**HURT)
        s.enemy(k,b*16,line*16+h/2)
    def lift(s,n,cx,a,b,speed):
        k=f'Lying Fire Bar {n} up and down';p=bar(n,True);h,w=p.shape[:2];s.kind(k,[p],Behavior=3,FlyStyle=7,FlyAngle=90,FlyDistance=abs(b-a)*16.,FlySpeed=speed,HitBoxWidth=w-4,HitBoxHeight=h-2,**HURT);s.enemy(k,cx*16,b*16+h/2)
    def still(s,n,lying,cx,cy):
        k=('Lying' if lying else 'Standing')+f' Fire Bar {n}';p=bar(n,lying);h,w=p.shape[:2]
        if k not in s.tpl:s.kind(k,[p],Behavior=0,HitBoxWidth=max(6,w-4),HitBoxHeight=max(6,h-4),**HURT)
        s.enemy(k,cx*16,cy*16+h/2)
    def turn(s,cx,cy,n,speed,arms=1,angle=45):
        for i in range(arms):s.enemy(3006,cx*16,cy*16+4,Length=n,Speed=speed,InitialAngle=(angle+180*i)%360)
    def text(s,t,x,y,**k):s.ev.append(dict(Type=6009,X=float(x+8),Y=float(y+16),Text=t,**k))
    def face(s,cx,cy):
        F=[s.art(f'Face{i}',img(f'face{i}')) for i in range(3)];s.ev.append(dict(Type=6044,X=cx*16.,Y=cy*16+19.,PixelArtID=','.join(F),Scale=1,Delay=60,IsFront=False))
    def quest(s,x,y,item):s.tile(2,(x,y));s.item(item,(x,y)) if item else None
def dark(m):
    """the vents: the same room at half its light, the black shaft and the round covers on top"""
    P=RGB(m)*.503;b=RGB('block');r=img('round');r=r[:32,:32]
    for x,y in WAY[m]:P[y*16:y*16+32,x*16:x*16+32]=b
    for x,y in VENT[m]:
        P[y*16:y*16+32,x*16:x*16+32]=0;q=P[y*16:y*16+32,x*16:x*16+32];k=r[...,3]>0;q[k]=r[...,:3][k]
    return P
def ways(m):return two(*WAY[m],*VENT[m])
E2=96
def main():
    a=Room([(RGB('H1'),OPEN['H1'],0),(RGB('H2'),OPEN['H2'],E2)],None,None,144,15) if False else Room([(RGB('H1'),OPEN['H1'],0),(RGB('H2'),OPEN['H2'],E2)],0,None,144,15)
    a.kw['MVRKeyCoinsAllAreas']=True;a.scenery();a.tile(1,(14,7));a.quest(15,7,2024);a.quest(83,3,2024);a.quest(E2+23,3,2024);a.tile(176,(83,7),(E2+16,3),(E2+30,3))
    a.tile(178,*rects((61,10,61,12),(69,2,69,6),(77,10,77,12),(E2+12,10,E2+12,12),(E2+3,7,E2+7,7)));a.tile(182,*rects((E2+18,10,E2+18,12),(E2+31,10,E2+31,12)))
    a.item(2001,*[(x,11) for x in(41,42,45,46,49,50)],(63,4),(64,3),(65,3),(66,4))
    for x,y in((7.5,11.5),(29.5,3.5),(80.5,3.5),(86.5,3.5)):a.face(x,y)
    for i,(x,y) in enumerate(VENT['H1']+[(E2+x,y) for x,y in VENT['H2']],1):a.door(x+1,y+2,i,'Sub1')
    a.door(71.5,7,20,'');a.door(E2+5.5,13,20,'');a.door(E2+23.5,13,21,'Sub4')
    a.text('Press',536,128-8,Scale=1,Color=0xF8AC54);a.text('UP',544,144-8,Scale=2,Color=0xF80000);a.text('To Enter',528,168-8,Scale=1,Color=0xF8AC54);a.text('Vents',536,176-8,Scale=1,Color=0xF8AC54);return a
def vents():
    a=Room([(dark('H1'),ways('H1'),0),(dark('H2'),ways('H2'),E2)],0,'Sub1',144,15);a.scenery();a.tile(176,(83,7),(E2+16,3),(E2+30,3))
    a.item(2001,*[(24,4),(24,5),(25,8),(25,9),(27,4),(28,4),(61,6),(62,6),(61,12),(62,12),(65,8),(65,9),(80,8),(80,9),(81,5),(81,6),(80,12),(81,12)],*[(E2+x,y) for x,y in((5,4),(5,5),(6,8),(6,9),(30,12),(31,12),(36,4),(37,4),(40,8),(41,9))])
    a.turn(27.4,6.5,6,1.5);a.glide(19,False,62.6,67.4,7.6,.5);a.glide(19,False,E2+3.6,E2+6.6,7.6,.5);a.turn(E2+23.5,10.5,5,-1.5,2);a.lift(11,E2+42,2.2,12.4,.75)
    for i,(x,y) in enumerate(VENT['H1']+[(E2+x,y) for x,y in VENT['H2']],1):a.door(x+1,y+2,i,'')
    return a
def tall():
    a=Room([(RGB('T'),OPEN['T'],0)],0,'Sub2',32,47);a.scenery();a.quest(2,23,2024);a.tile(176,(18,7),(22,23),(14,41));a.tile(178,*rects((11,39,11,44),(10,16,15,16)));a.tile(182,*rects((18,37,22,37),(3,27,7,27)))
    a.still(16,False,16.5,6.5);a.still(11,False,8.6,24);a.still(11,False,16.5,24)
    for i,(x,y) in enumerate(VENT['T'],1):a.door(x+1,y+2,i,'Sub3')
    a.door(3.8,45,22,'Sub4');a.door(13,36,23,'');a.door(8.5,11,23,'');a.door(13,27,24,'Sub4');return a
def tallvents():
    a=Room([(dark('T'),ways('T'),0)],0,'Sub3',32,47);a.scenery();a.quest(14,15,2024);a.tile(176,(18,7),(22,23),(14,41));a.solid.discard((14,15))
    a.item(2001,*[(3,22),(3,23),(3,30),(3,31),(5,34),(6,34),(6,40),(7,40),(9,32),(10,32),(10,26),(11,26),(13,34),(14,34),(16,26),(17,26),(16,44),(17,44),(19,36),(19,37),(20,40),(21,41),(8,4),(9,4),(16,4),(17,4),(3,6),(3,7),(16,10),(17,10)])
    for x in(6.5,11,15,19.5):a.turn(x,6.4,5,1.5)
    a.glide(5,False,5,15,34.6,.5);a.glide(5,False,2.6,7.4,22,.4);a.rise(11,10,42,48.5,.5);a.glide(5,True,.6,3.2,41.5,.25);a.glide(9,True,5.4,10.8,27.4,.5);a.glide(5,True,21.4,25,37.4,.35)
    for x,y,w,h in((9,45,2,2),(0,41,3,1),(8,27,6,1),(23,37,3,1)):a.cover(x,y,w,h)                       # the walls these bars come out of
    a.still(11,True,13,18.6)
    for i,(x,y) in enumerate(VENT['T'],1):a.door(x+1,y+2,i,'')
    return a
def ends():
    c=RGB('CP');e=c.copy();e[11*16:13*16,19*16+8:21*16+8]=c[11*16:13*16,4*16+8:6*16+8];a=Room([(c,OPEN['CP'],0),(e,OPEN['CP'],32),(np.zeros((240,416,3),np.float32),rects((0,0,25,12)),64)],0,'Sub4',96,15)
    f=c[13*16:15*16,8*16:10*16];a.A[208:240,64*16:90*16]=np.tile(f,(1,13,1));a.A[240:]=a.A[224:240];d=img('dev')[...,:3];a.A[:208,64*16:]=(10,8,40);y,x=np.nonzero((d[:206,:416,2]>150)&(d[:206,:416,0]<130)&(d[:206,:416,2]>d[:206,:416,0]*1.5));a.A[y,64*16+x]=(40,140,248);a.scenery()
    for x in(0,32):a.face(x+10.5,3.5);a.face(x+15.5,3.5)
    a.item(2003,(12,12));a.obj(6018,13*16-4,13*16);a.door(5.5,13,21,'');a.door(20.5,13,22,'Sub2')
    a.door(32+12.5,13,24,'Sub2');a.obj(6028,32*16+13*16,7*16+8);a.door(32+20,13,25,'',Locked=True);a.door(32+21,13,26,'',Locked=True)
    I=np.asarray(Image.open(S3+'MapObjectUnderGround.png').convert('RGBA')).astype(np.float32);x0,y0,x1,y1=map(int,json.load(open(S3+'MapObject.sprite',encoding='utf-8-sig'))['Frames'][61]['Rect'].split());a.obj(6040,84*16,13*16,PixelArtID=a.art('DoorOpen',I[y0:y1+1,x0:x1+1]),Scale=1,IsFront=False)
    x=64;a.door(x+20,13,25,'');a.door(x+21,13,26,'',Locked=True);a.item(2039,(x+5,10),(x+11,10),(x+17,10));d=img('dev')[...,:3]
    a.text('Dev Room',x*16+176,24,Scale=1,Color=0xFFFFFF);a.text('Pixel Art Showcase',x*16+136,40,Scale=1,Color=0xFFFFFF)
    for i,(px,py,w,h) in enumerate(((33,65,33,33),(80,65,33,33),(128,65,33,33),(176,65,33,33),(227,67,26,27),(272,65,33,33),(320,65,33,33),(376,65,16,33),(33,112,33,31),(83,115,26,26),(128,112,33,33),(174,110,38,38),(222,110,38,38),(270,110,38,38),(320,112,16,33),(368,112,33,17))):
        p=d[py:py+h,px:px+w];bg=np.array([10,8,40.]);al=(np.abs(p-bg).max(2)>(26 if i!=5 else 9))*255.
        if i==5:al[:]=255;p=p*0
        n=a.art(f'Dev{i}',np.dstack([p,al]));a.obj(6040,x*16+px+w/2,py+h,PixelArtID=n,Scale=1,IsFront=False)
    return a
if __name__=='__main__':
    themes();L=[main(),vents(),tall(),tallvents(),ends()];st=[(40,206),(25*16,206),(60,718),(8*16,718),(88,206)]
    write('Ventilation Venture (recreation)',"TheLBcats (recreated from the author's own video)",L,st,time=999)
    for i,(a,s) in enumerate(zip(L,st)):
        n,a.name=a.name,None;write(f'vv{i}','test',[a],[s],time=600,out=f'C:/mvr_video/work/vv{i}.sfmb_map');a.name=n
