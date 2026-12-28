"""ma.py: Mirrored Mansion (TheLBcats), rebuilt from the video "4 SMB3 Levels". Art: mastitch.py, maart.py, mafix.py, masky.py, mabrk.py.
The house is walked twice: there in the light, back in the dark. The dark halves are second, darkened copies further right in the same area, with the face blocks the other way round."""
import sys,os,json;sys.path[:0]=['C:/mvr_video/work/kit']
import numpy as np
from PIL import Image
from kb import rects,write,SOLID,SEMI
import ec
from ec import S3,DZ,OUT
D='C:/mvr_video/yt/ma/';SKY=dict(Out=(60,83,96),In=(0,0,0));TH={k:'Mansion'+k+'Stage' for k in SKY}
img=lambda n:np.asarray(Image.open(D+f'art/{n}_.png').convert('RGBA')).astype(np.float32);c=lambda x,y,x1=None,y1=None:(slice(y*16,((y if y1 is None else y1)+1)*16),slice(x*16,((x if x1 is None else x1)+1)*16))
H1=img('h1');FACE=H1[c(35,3)].copy();OPEN=H1[c(4,24)].copy();DOOR=H1[c(42,6,43,7)].copy();DIM=.62
def themes():
    T=np.asarray(Image.open(S3+'TileCastle.png').convert('RGBA')).copy();t=lambda i:(slice(i//16*16,i//16*16+16),slice(i%16*16,i%16*16+16))
    for i in(SOLID,SEMI,11,12,13,14,15,27,28,29,30,31,46,47):T[t(i)]=0;T[i//16*16+15,i%16*16+8]=(60,40,30,40)
    T[t(SOLID)]=0
    M=np.asarray(Image.open(S3+'MapObject.png').convert('RGBA')).copy();R=json.load(open(S3+'MapObject.sprite',encoding='utf-8-sig'))['Frames']
    for f in(46,47,48,49,50,57,60,61):x0,y0,x1,y1=map(int,R[f]['Rect'].split());M[y0:y1+1,x0:x1+1]=0;M[y0+1,x0+1]=(0,0,0,40)
    base={k:'' for k in('BGM','BulletSprite','DisplayName','EffectSprite','EnemySprite','HelmetSprite','HudSprite','ItemSprite','LiquidSprite','MapObjectSprite','NPCSprite','PipeSprite','TileSprite','VehicleSprite','CrateSprite')}
    th=[dict(base,Name=TH[k],DisplayName=f'Mirrored Mansion {k} (one stage)',Background='',BgColor=TH[k],DisplayOrder=90,StageOnly=True,Environment=0,FixBumpyGroundContactPoints=True,Layers='Autumn,BigClouds2' if k=='Out' else '',MapObjectSprite='MapObject'+TH[k]) for k in SKY]
    j={"_credit":"Recovered from TheLBcats' video '4 SMB3 Levels' (tools/showcase).","GameThemeDefinitions":{"BgColorDefinition":[dict(Name=TH[k],Color=s[0]<<16|s[1]<<8|s[2]) for k,s in SKY.items()],"ThemeDefinition":th}}
    for B in(DZ,OUT):
        os.makedirs(B+'Sprite',exist_ok=True);os.makedirs(B+'ThemeAddOns',exist_ok=True)
        for n in TH.values():Image.fromarray(T).save(B+f'Sprite/Tile{n}.png');Image.fromarray(M).save(B+f'Sprite/MapObject{n}.png')
        json.dump(j,open(B+'ThemeAddOns/MirroredMansion.json','w'),indent=1)
def face(a,shut=(),open_=()):
    """face blocks: grey = solid, dotted = open; on black an open one is only a shadow"""
    src=a.copy()
    for y,x in open_:
        b=a[c(x,y)];lit=any(src[c(min(a.shape[1]//16-1,max(0,x+dx)),min(a.shape[0]//16-1,max(0,y+dy)))][...,:3].mean()>185 for dx in(-1,0,1) for dy in(-1,0,1));b[...]=OPEN if lit else np.dstack([FACE[...,:3]*.3,FACE[...,3]])
    for y,x in shut:a[c(x,y)]=FACE
cells=lambda *R:sorted((y,x) for x,y in rects(*R))
def sheet(w,h,*P):
    """pictures side by side on one long picture, black between them"""
    o=np.zeros((h*16,w*16,4),np.float32);o[...,3]=255
    for x,a in P:q=a[:h*16];o[:q.shape[0],x*16:x*16+q.shape[1]]=q
    return o
dark=lambda a,k=DIM:np.dstack([a[...,:3]*k,a[...,3]])
class Room(ec.Room):
    def __init__(s,k,art,name,solid,semi=()):
        super().__init__('A',art,name,solid,semi);s.theme='Mansion'+k
        F=np.load(D+'a.npy',mmap_mode='r')
        q=np.asarray(F[650])[103:135,253:285].astype(np.float32);bg=q.max(2)<42                      # the giant Boo, from a bright still moment
        from scipy import ndimage as nd
        l,n=nd.label(bg);edge=set(l[0])|set(l[-1])|set(l[:,0])|set(l[:,-1]);bg=np.isin(l,[i for i in edge if i]);q=np.dstack([q,np.where(bg,0,255.)]);l,n=nd.label(q[...,3]>0);z=np.bincount(l.ravel());z[0]=0;q[l!=z.argmax()]=0
        s.boo=q[:,::-1]
    def web(s,x,y):
        for dx,n in((-1,2),(0,4),(1,2)):s.obj(6019,(x+dx)*16,(y+n/2)*16,Length=n)
    def ladder(s,x,top,bottom):s.obj(6019,x*16,bottom*16,Length=bottom-top)
    def door(s,x,floor,pair,to,**k):s.obj(6023,x*16,floor*16,PairIndex=pair,StageName=to,**k)
    def text(s,x,y,t,scale=1,color=0xE03020):s.ev.append(dict(Type=6009,X=x*16.,Y=y*16.+s.dy*16,Text=t,Scale=scale,Color=color,Shadow=True))
    def big(s,x,y,d=20,ang=90):
        n='Giant Boo' if ang==90 else 'Giant Boo Guard'
        if n not in s.tpl:s.kind(n,[s.boo],8,Behavior=3,FlyStyle=7,FlyAngle=float(ang),FlyDistance=float(d),FlySpeed=.7,HitBoxWidth=22,HitBoxHeight=24,OnStomp=0,OnSpinJump=0,OnHitFireBall=0,OnHitIceBall=0,OnHitShell=0,CanHurtPlayer=True,CanBeEaten=False)
        s.enemy(n,x*16,y*16+16)
    def small(s,*C):
        for x,y in C:s.enemy(3033,x*16,y*16)
    def red(s,*C):s.item(2024,*C)
P2=lambda x,y:((x,y),(x+1,y))
def main():
    o=img('out');g=img('goal');a=np.zeros((240,80*16,4),np.float32);a[:,:416]=o
    for x in range(26,37):
        for y in range(15):a[c(x,y)]=o[c(25,y)]
    for x in(*range(37,48),*range(74,80)):
        for y in range(15):a[c(x,y)]=g[c(17+x%7,y)]
    a[:,48*16:74*16]=g
    for x in range(48,56):
        a[c(x,13)]=0
        a[c(x,14)]=g[c(9+x%6,10)]
    a[c(52,2,53,3)]=(0,0,0,255);a[c(52,2,53,3)]=DOOR
    S=rects((0,13,8,14),(9,12,14,14),(15,11,17,14),(21,11,25,14),(24,0,25,8),(26,-1,47,14),(48,-1,73,-1),(48,0,55,0),(48,4,55,5),(48,14,55,14),(56,10,63,14),(64,0,79,14),(74,-1,79,-1))
    r=Room('Out',a,None,S,rects((18,11,20,11)));r.scenery();r.obj(6039,8*16,2*16)
    r.pipe(24,9,2,PipeType=4,StageName='Sub1',ExitIndex=1,UseAsExitIndex=9);r.text(7,3.4,'Mirrored',2,0x101010);r.text(7,5,'Mansion',2,0x101010);r.text(7,6.8,'By: TheLBcats',1,0x101010)
    r.door(53,4,14,'Sub1');r.text(51,6.9,'EXIT');[r.text(48.5,7.7+i*.55,t) for i,t in enumerate(('Go through','the key door','to make this','faster :)'))];[r.obj(6022,X*16,Y*16,SignDirection=d) for X,Y,d in((50,12.2,2),(54,12.2,2),(58.4,4.4,5),(58.4,6.4,3))];r.red((59,5),(60,5));r.item(2003,(49,12),(54,12));r.obj(6028,52*16,13*16);return r
def h1solid(o,shut):
    R=[(0,-1,72,0),(0,1,5,18),(0,19,4,22),(0,26,4,30),(5,29,72,30),(5,1,6,19),(9,8,38,17),(9,18,12,19),(21,18,25,19),(34,18,38,19),(21,23,25,28),(34,23,38,28),(47,8,54,28),(63,4,63,25),(64,4,72,25),(72,1,72,30)]
    return rects(*[(x0+o,y0,x1+o,y1) for x0,y0,x1,y1 in R])|{(x+o,y) for y,x in shut}
def h1semi(o):return rects(*[(x0+o,y,x1+o,y) for x0,y,x1 in((39,8,46),(39,17,46),(44,21,46),(44,25,46),(55,8,57),(60,8,62),(60,4,62),(60,14,62),(55,21,57),(14,27,14),(16,27,17),(19,27,19),(27,27,27),(29,27,30),(32,27,32),(40,27,40),(45,27,45))])
def house1():
    a=H1.copy();b=img('h1d');K=87
    for q in(a,b):q[c(64,1,71,3)]=(0,0,0,255);q[32:64,1064:1096]=DOOR
    sa=cells((7,19,8,19),(35,1,35,7),(63,1,63,3),(63,26,63,28));oa=cells((4,23,4,25),(19,23,20,23),(26,23,27,23),(32,23,33,23));sb=oa;ob=cells((35,1,35,7),(7,8,8,8),(7,19,8,19),(63,1,63,3),(63,26,63,28))
    a[c(7,18,8,18)]=(0,0,0,255);face(a,sa,oa);face(b,sb,ob);A=sheet(160,31,(0,a),(K,dark(b)))
    S=h1solid(0,sa)|rects((7,1,34,18),(0,23,1,23))|h1solid(K,sb)|rects((73,-1,86,30),(159,0,159,30),(K+71,26,K+72,26))
    r=Room('In',A,'Sub1',S,h1semi(0)|h1semi(K));r.scenery()
    r.pipe(1,24,3,UseAsExitIndex=1);r.coins((15,24),(16,24),(29,25),(30,25),(41,24),(42,24),(42,14),(43,14),(50,6),(51,6),(57,15),(58,25),(59,25))
    for o in(0,K):r.web(43+o,11);r.web(59+o,11);r.web(58+o,17);r.web(60+o,23)
    r.enemy(3021,10*16,29*16);r.item(2002,(23,22));r.door(43,8,11,'Sub2',Locked=True);r.item(2025,(57,28));r.small((61.5,14),(56.5,21))
    # the way back, in the dark
    r.pipe(K+71,27,2,UseAsExitIndex=2);r.obj(6018,(K+69)*16,29*16)
    r.red(*[(K+x,y) for x,y in(*P2(66,27),*P2(57,26),*P2(60,18),*P2(57,13),(61,12),(61,11),*P2(52,5),*P2(48,6),*P2(45,3),*P2(41,5),*P2(38,3),*P2(33,6),*P2(30,4),*P2(27,5),*P2(24,3),*P2(20,6),*P2(16,4),*P2(13,5),*P2(10,3),*[(x,y) for x in(7,8) for y in(11,14,17)],*P2(16,25),*P2(29,21),*P2(42,22))])
    r.item(2025,(K+9,28));r.big(K+61.5,16);r.big(K+56.7,24);r.big(K+38.5,4.5);r.small((K+61.5,14),(K+56.5,21));r.door(K+67.5,4,14,'',Locked=True);return r
def hall():
    h=img('hall');t=img('thw');h[c(24,8,31,9)]=h[c(40,8,47,9)];h[c(82,14,95,14)]=h[c(56,8,69,8)];A=sheet(144,15,(0,dark(h,.8)),(112,t))
    S=rects((0,-1,97,1),(0,2,1,14),(70,2,97,3),(2,8,23,14),(24,14,81,14),(32,8,39,14),(48,8,81,14),(82,14,97,14),(96,4,97,13),(98,-1,143,1),(98,2,111,14),(112,13,143,14),(112,2,113,9),(123,2,126,4),(136,2,143,9),(138,10,143,12))
    r=Room('In',A,'Sub2',S,rects((24,8,31,8),(40,8,47,8),(93,7,95,7)));r.scenery();r.door(4,8,11,'Sub1')
    r.enemy(3003,26.5*16,8*16);r.enemy(3003,29.5*16,8*16);r.enemy(3003,42.5*16,13*16);r.enemy(3003,45.5*16,13*16);r.enemy(3021,36*16,8*16)
    for x in(54,66,75):r.enemy(3025,x*16,8*16)
    r.coins((20,6),(21,6),(39,6),(40,6),(50,5),(51,5),(63,6),(64,6),(84,8),(87,6),(88,6));r.web(85,12);r.web(90,9);r.small((87.5,10.5),(92.5,11));r.item(2025,(94,5));r.door(59,8,12,'Sub3',Locked=True)
    K=112;r.pipe(K+1,11,3,UseAsExitIndex=3);r.solid|=rects((K,10,K+1,10),(K+25,10,K+25,10));r.obj(6018,(K+3)*16,13*16);r.item(2001,(K+5,11));r.item(2002,(K+7,12));r.thwomp(K+13,9,big=True)
    r.big(K+7,9.5);r.big(K+19.5,9.5);r.small((K+22.5,13));r.red((K+17,11),(K+18,10),(K+21,10),(K+22,11));r.text(K+16.2,8.2,'Red coins are');r.text(K+16.2,8.9,'NOT required!');r.pipe(K+24,11,2,PipeType=4,StageName='Sub3',ExitIndex=4,UseAsExitIndex=8);return r
def h2solid(o,shut):
    R=[(0,-1,109,1),(0,2,1,19),(0,23,1,30),(0,29,109,30),(14,2,27,7),(6,8,27,16),(6,17,9,17),(10,17,14,19),(15,17,22,17),(23,17,27,19),(10,23,14,28),(23,23,27,28),(36,8,43,25),(52,2,53,13),(58,2,59,13),(52,13,59,13),(68,8,75,23),(84,2,109,17),(100,18,104,18),(100,21,104,23),(108,21,109,28)]
    return rects(*[(x0+o,y0,x1+o,y1) for x0,y0,x1,y1 in R])|{(x+o,y) for y,x in shut}
def h2semi(o):return rects(*[(x0+o,y,x1+o,y) for x0,y,x1 in((4,8,5),(2,11,3),(4,14,5),(2,17,3),(28,8,35),(28,23,35),(44,8,46),(49,8,51),(44,14,46),(60,8,62),(65,8,67),(65,14,67),(76,8,78),(81,8,83),(76,21,99),(105,21,107),(3,27,3),(5,27,6),(8,27,8),(16,27,16),(18,27,19),(21,27,21))])
def house2():
    a=img('h2');b=img('h2d');K=130;dn=cells((2,23,3,23),(8,23,9,23),(15,23,16,23),(21,23,22,23),(28,19,35,19));up=cells((1,20,1,22),(68,24,68,28),(75,24,75,28),(105,21,107,21))
    for q in(a,b):
        q[c(100,18,104,18)]=q[c(100,19,104,19)].copy();q[c(100,19,104,20)]=(0,0,0,255);q[c(102,26,104,27)]=q[c(98,26,100,27)]
    face(a,up,dn);face(b,dn,up);A=sheet(240,31,(0,a),(K,dark(b)))
    S=h2solid(0,up)|h2solid(K,dn)|rects((110,-1,129,30),(108,18,109,18),(K+108,18,K+109,18),(K,20,K+1,20))
    semi={q for q in h2semi(0)|h2semi(K) if not(K+105<=q[0]<=K+107 and q[1]==21)}
    r=Room('In',A,'Sub3',S,semi);r.scenery()
    for o in(0,K):
        r.ladder(32+o,8,23);r.ladder(32+o,23,29);r.ladder(80+o,8,21)
        for q in((48,11),(50,16),(50,20),(56,20),(62,16),(62,20),(64,11)):r.web(q[0]+o,q[1])
    r.door(8,8,12,'Sub2');r.obj(6018,11*16,8*16);r.coins(*P2(3,9),*P2(3,12),*P2(3,15),*P2(17,21),*P2(30,26),*P2(38,4),*P2(55,16),*P2(55,24),*P2(71,3),*P2(74,3),(102,20),(103,20),(101,20))
    r.tile(2,(51,4),(60,4),(83,4));r.enemy(3033,32*16,15*16,CirclingBuddies=1);r.small((39,4),(43,6),(44.5,14),(66.5,14));r.big(53,16);r.big(59.2,16);r.big(72,4.5);r.big(86,17.5)
    r.pipe(108,19,2,PipeType=4,StageName='Sub2',ExitIndex=3,UseAsExitIndex=8)
    # the way back, in the dark, along the bottom
    r.pipe(K+108,19,2,UseAsExitIndex=4);r.text(K+102,25,'EXIT');r.small((K+93,27),(K+85,27))
    r.red(*[(K+x,y) for x,y in(*P2(96,27),*P2(89,26),*P2(80,27),*P2(64,26),*P2(55,25),*P2(46,26),*P2(33,21),*P2(16,20),*P2(4,20))]);r.enemy(3013,(K+58)*16,29*16);r.enemy(3014,(K+49)*16,29*16);r.text(K+4,21.5,'EXIT')
    r.pipe(K+1,21,3,PipeType=4,StageName='Sub4',ExitIndex=5,UseAsExitIndex=8);return r
def wing():
    a=img('brk');q=np.zeros((240,128*16,4),np.float32);q[:,:a.shape[1]]=a;q[:,127*16:]=(0,0,0,255);inside=q[:,103*16:].copy();face(q,(),cells((103,4,103,6),(111,7,112,7),(117,7,118,7)));q[:,103*16:]=dark(q[:,103*16:])
    S=rects((0,-1,1,9),(0,12,1,14),(2,12,7,14),(8,11,13,14),(14,10,19,14),(20,9,25,14),(46,5,53,14),(71,5,78,14),(79,13,84,14),(85,12,90,14),(91,11,96,14),(97,10,102,14),(103,-1,110,3),(103,7,110,14),(111,-1,118,1),(111,13,118,14),(119,-1,127,3),(119,7,127,14),(125,4,127,4),(127,5,127,6))
    r=Room('Out',q,'Sub4',S,rects((112,11,112,11),(114,11,115,11),(117,11,117,11)));r.scenery();r.obj(6039,60*16,2*16);r.pipe(125,5,2,UseAsExitIndex=5);r.text(110,4.8,'EXIT');r.obj(6018,95*16,11*16);r.item(2002,(82,11))
    for w in((82,7),(68,7),(63,10),(58,5),(42,5),(35.5,10),(29.5,5)):r.web(*w)
    r.red(*P2(114,9),*P2(99,8),*P2(93,9),*P2(80,4),*P2(74,2),*P2(65,8),*P2(60,7),*P2(55,3),*P2(49,3),*P2(44,2),*P2(39,8),*P2(32,7),*P2(26,6),*P2(22,7),*P2(16,8),*P2(10,9))
    r.enemy(3033,(63.5)*16,5*16,CirclingBuddies=1);r.big(74,3.2,30,0);r.big(49,3.2,30,0);r.pipe(1,10,3,PipeType=4,StageName='Sub1',ExitIndex=2,UseAsExitIndex=8);r.text(3.5,8.5,'EXIT');return r
if __name__=='__main__':
    themes();L=(main,house1,hall,house2,wing);S=[(2*16,12*16),(3*16,25*16),(4*16,7*16),(8*16,7*16),(123*16,6*16)]
    for i,f in enumerate(L):b=f();b.name=None;write('ma%d'%i,'test',[b],[S[i]],out='C:/mvr_video/work/ma%d.sfmb_map'%i)
    write('Mirrored Mansion (recreation)',"TheLBcats (recreated from the author's own video)",[f() for f in L],S,time=999)
