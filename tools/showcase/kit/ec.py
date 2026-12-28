"""ec.py: Entangled Citadel (TheLBcats), rebuilt from the video "4 SMB3 Levels". Art: ecart.py/ecfix.py (A,B,C) and the two still rooms D (goal) and E (red exit).
The trick of the level: one block under every upside-down vine runs a floor nobody sees. Half-block ledges = still Lifts whose deck this theme leaves out."""
import sys,os,json;sys.path[:0]=['C:/mvr_video/work/kit']
import numpy as np
from PIL import Image
from kb import Area,rects,write,SOLID,SEMI
P='C:/mvr_video/yt/ec/';S3='C:/Users/Anthony/Downloads/Multiverse Revival/Data/v7.25/Resources/GameThemes/SMB3/Sprite/';DZ='C:/mvr_video/dz/Resources/GameThemes/SMB3/';OUT='C:/mvr_video/out/SMB3/'
SKY=dict(A=(255,175,105),B=(5,35,50),C=(5,5,33),D=(0,0,0),E=(255,55,20))
rgba=lambda n:np.asarray(Image.open(P+n).convert('RGBA')).astype(np.float32)
cell=lambda x,y:(slice(y*16,y*16+16),slice(x*16,x*16+16))
def tidy(a):
    """specks and hair lines left over in the open sky go"""
    from scipy import ndimage as nd
    m=a[...,3]>127;l,n=nd.label(m,np.ones((3,3)));c=np.bincount(l.ravel());a[(c[l]<16)&m]=0;m=a[...,3]>127
    for ax in(0,1):
        t=m&~np.roll(m,1,ax)&~np.roll(m,-1,ax);k=np.ones((1,6) if ax==0 else (6,1));a[nd.binary_dilation(nd.binary_erosion(t,k),k)&t]=0
    return a
def art(n):
    a=rgba(f'art/{n}_.png')
    if n=='A':a[:32,:64]=a[:32,352:416]
    return tidy(a)
D0=rgba('D.png');E0=rgba('E.png');BRICK=E0[cell(18,10)].copy();TOP={x%4:D0[:32,x*16:x*16+16].copy() for x in(9,10,11,12)}
def widen(a,w):
    """light brick and the misty ceiling to the right end of the page"""
    o=np.zeros((240,w*16,4),np.float32);n=a.shape[1]//16;o[:,:n*16]=a[:240]
    for x in range(n,w):
        o[:32,x*16:x*16+16]=TOP[x%4]
        for y in range(2,15):o[cell(x,y)]=BRICK
    return o
def goal():
    a=D0.copy();g=(a[...,1]>a[...,0]+15)&(a[...,1]>90);near=g.copy()
    for s in(-1,1):near|=np.roll(g,s,0)|np.roll(g,s,1)
    sky=np.zeros(g.shape,bool);sky[32:136,32:384]=True;keep=near&(g|(a[...,:3].max(2)<60));keep[32:128,190:226]=False;keep[56:136,212:384]&=a[56:136,212:384,0]>0;a[sky&~keep]=0
    for x in(*range(0,5),*range(18,26)):a[:32,x*16:x*16+16]=TOP[x%4]
    for x in(0,1):a[cell(x,2)]=a[cell(x,4)];a[cell(x,3)]=a[cell(x,5)]
    for x in(2,3,4,21,22,23):a[cell(x,2)]=0;a[cell(x,3)]=0
    for x in(24,25):a[cell(x,2)]=a[cell(x,4)]
    for x in(2,3,22,23):a[cell(x,11)]=a[cell(x,10)];a[cell(x,12)]=a[cell(x,10)]
    for x in(12,13):a[cell(x,11)]=a[cell(x,10)];a[192:203,x*16:x*16+16]=a[160:171,x*16:x*16+16]
    return widen(tidy(a),32)
def redroom():
    a=E0.copy()
    for x in(*range(0,4),*range(18,26)):a[:32,x*16:x*16+16]=TOP[x%4]
    for x in(0,1):a[cell(x,2)]=D0[cell(x,4)];a[cell(x,3)]=D0[cell(x,5)]
    a[32:208,32:96]=0;a[32:39,368:384]=a[32:39,304:320];a[48:64,204:224]=a[80:96,204:224];a[64:80,204:224]=a[168:184,204:224];a[cell(13,7)]=a[cell(13,9)];a[cell(14,8)]=a[cell(14,10)]
    s=np.zeros(a.shape[:2],bool);s[32:118,96:256]=True;red=(a[...,0]>180)&(a[...,1]<100)&(a[...,2]<80);a[s&red]=0;a[48:82,224:232]=0;a[96:107,224:240]=0
    for y in range(2,15):
        for x in(24,25):a[cell(x,y)]=BRICK
    return widen(tidy(a),32)
def tower(top,h=240):
    """one round tower: white bricks in the light, only its joints in the shade; taken over from the still room, body repeated"""
    q=D0[62:136,287:323];o=np.zeros((h,36,4),np.float32);v=q[...,:3].max(2);k=np.where(v>115,2,np.where(v>30,1,0));k[:, :0]=0;k[17:,34:]=0
    body=k[18:26].copy();body[:,3]=1;body[:,31:33]=1;body[:,4]=0;body[:,33:]=0;body[:,:3]=0
    K=np.zeros((h,36),int);n=min(18,h-top);K[top:top+n]=k[:n]
    for y in range(top+18,h):K[y]=body[(y-top-18)%8]
    o[K==2]=(255,255,255,170);o[K==1]=(72,112,108,170);return o
def towers():
    L=np.zeros((240,512,4),np.uint8)
    for x,t in((62,126),(206,95),(287,62),(447,143)):T=tower(t);m=T[...,3]>0;L[:,x:x+36][m]=T[m]
    return L
TH={k:'Entangled'+k+'Stage' for k in SKY}
def themes():
    T=np.asarray(Image.open(S3+'TileCastle.png').convert('RGBA')).copy();c=lambda i:(slice(i//16*16,i//16*16+16),slice(i%16*16,i%16*16+16));T[c(SOLID)]=0;T[c(SEMI)]=0;T[SEMI//16*16+15,SEMI%16*16+8]=(60,40,30,40)
    M=np.asarray(Image.open(S3+'MapObject.png').convert('RGBA')).copy();R=json.load(open(S3+'MapObject.sprite',encoding='utf-8-sig'))['Frames']
    for f in(8,9,10):x0,y0,x1,y1=map(int,R[f]['Rect'].split());M[y0:y1+1,x0:x1+1]=0;M[y1,x0]=(60,60,60,2)
    base={k:'' for k in('BGM','BulletSprite','DisplayName','EffectSprite','EnemySprite','HelmetSprite','HudSprite','ItemSprite','LiquidSprite','MapObjectSprite','NPCSprite','PipeSprite','TileSprite','VehicleSprite','CrateSprite')};th=[]
    for i,(k,s) in enumerate(SKY.items()):th.append(dict(base,Name=TH[k],DisplayName=f'Entangled Citadel {i+1} (one stage)',Background='',BgColor=TH[k],DisplayOrder=90,StageOnly=True,Environment=0,FixBumpyGroundContactPoints=True,Layers='EntangledTowers,BigClouds2',MapObjectSprite='MapObject'+TH[k]))
    j={"_credit":"Recovered from TheLBcats' video '4 SMB3 Levels' (tools/showcase).","GameThemeDefinitions":{"BgColorDefinition":[dict(Name=TH[k],Color=s[0]<<16|s[1]<<8|s[2]) for k,s in SKY.items()],
        "BgLayerDefinition":[dict(AutoScrollH=0.,AutoScrollV=0.,FixedTo=1,Name='EntangledTowers',ScrollRatio=.33,ScrollRatioY=.33,UseSameScrollRatioForXY=False)],"ThemeDefinition":th}}
    for B in(DZ,OUT):
        os.makedirs(B+'Sprite',exist_ok=True);os.makedirs(B+'ThemeAddOns',exist_ok=True);[(Image.fromarray(T).save(B+f'Sprite/Tile{n}.png'),Image.fromarray(M).save(B+f'Sprite/MapObject{n}.png')) for n in TH.values()];Image.fromarray(towers()).save(B+'Sprite/LayerEntangledTowers.png')
        json.dump({"Frames":[{"Offset":"0.0 0.0","Rect":"0 0 511 239"}],"NamedAnimations":None,"SubPositions":"","Version":"Neoarc's Sprite v2.0"},open(B+'Sprite/LayerEntangledTowers.sprite','w'));json.dump(j,open(B+'ThemeAddOns/EntangledCitadel.json','w'),indent=1)
class Room(Area):
    def __init__(s,k,art,name,solid,semi=()):super().__init__(art,solid,semi,theme='Entangled'+k,name=name,env=0,pages=art.shape[1]//256,GameTheme='SMB3',dy=1,AbilityFlag=0x2f3,MVRKeyCoinsAllAreas=True)
    def scenery(s,cw=160,ch=128):
        H,W=s.A.shape[:2];L=[]
        for y in range(0,H,ch):
            for x in range(0,W,cw):
                p=s.A[y:y+ch,x:x+cw]
                if (p[...,3]>127).any():n=s.art(f'Scenery_{x//cw}_{y//ch}',p);L.append(dict(Type=6040,X=float(x+p.shape[1]/2),Y=float(y+p.shape[0]),PixelArtID=n,Scale=1,IsFront=False))
        s.ev=L+s.ev
    def ledge(s,x,n,top):s.obj(6003,(x+n/2)*16,top*16+8,BridgeType=0,Length=n)
    def thwomp(s,cx,bottom,d=0,big=False):s.enemy(3024,cx*16,bottom*16,Direction=d,**(dict(PowerUp=True) if big else {}))
    def pipe(s,x,y,d,n=2,**k):s.mapobj(1001,x,y,Direction=d,Length=n,**k)
    def coins(s,*c):s.item(2001,*c)
def roomA():
    S=rects((0,0,143,1),(0,13,25,14),(26,10,41,14),(42,6,49,14),(50,13,143,14),(54,2,55,7),(64,6,71,12),(80,2,81,7),(86,2,87,7),(96,6,103,12),(104,10,119,12),(112,2,113,7),(126,6,127,10),(132,6,133,12),(142,2,143,12))
    a=Room('A',widen(art('A'),144),None,S);a.scenery()
    for q in((54,4,8.5),(62,12,5.5),(74,8,8.5),(86,4,8.5),(94,12,5.5),(118,2,5.5),(124,12,5.5),(128,4,8.5)):a.ledge(*q)
    a.tile(1,(39,6),(41,6));a.tile(2,(40,6),(78,4));a.item(2024,(118,4));a.obj(6022,84*16,6*16-4,SignDirection=0)
    a.coins((20,11),(21,11),(37,4),(38,4),(43,4),(44,4),(60,4),(59,5),(59,7),(60,8),(75,7),(76,7),(92,4),(91,5),(91,7),(92,8),(97,4),(98,4),(101,4),(102,4),(138,7),(139,7))
    a.thwomp(60,4.7);a.thwomp(84,6.1,big=True);a.thwomp(92,4.3);a.thwomp(116,5);a.thwomp(122.5,5)
    a.pipe(138,11,1,PipeType=4,StageName='Sub1',ExitIndex=1,UseAsExitIndex=9);return a
def roomB():
    S=rects((0,0,175,1),(0,2,1,14),(2,13,11,14),(12,11,13,14),(22,11,23,14),(24,13,34,14),(35,11,36,14),(8,2,27,4),(12,5,23,7),(28,8,30,9),(31,2,46,3),(31,4,34,4),(35,4,46,4),(35,5,40,7),(45,8,46,14),(47,10,52,14),(51,8,52,9),(51,2,66,4),(63,5,66,9),(63,10,66,10),(71,7,74,10),
        (79,7,82,14),(83,10,86,14),(87,7,92,14),(91,5,92,6),(100,5,101,14),(102,7,105,14),(106,10,109,14),(110,2,127,6),(118,7,119,8),(128,10,131,14),(132,7,137,14),(136,5,137,6),(146,5,147,14),(148,7,151,14),(152,10,155,14),(156,13,157,14),(158,10,161,14),(162,2,175,14))
    V=rects((14,9,21,9),(12,9,23,9),(35,9,40,9),(41,6,46,6),(51,6,60,6),(60,12,74,12),(67,10,70,10),(91,3,101,3),(110,8,115,8),(122,8,127,8),(136,3,147,3))
    a=Room('B',widen(art('B'),176),'Sub1',S,V-S);a.scenery();a.ledge(67,4,7.5);a.pipe(4,3,4,UseAsExitIndex=1);a.obj(6018,7*16,13*16);a.item(2024,(29,6))
    a.coins((26,11),(27,11),(31,11),(32,11),(48,9),(49,9),(68,6),(69,6),*[(x,y) for x in(76,77) for y in(3,4,5)],(118,10),(119,10),(117,11),(120,11))
    a.thwomp(17.5,15,2);a.thwomp(38.5,15,2);a.thwomp(54.5,15,2);a.thwomp(58.4,10,3);a.thwomp(29.5,4.6);a.thwomp(77,15,2);a.thwomp(95,15,2);a.thwomp(98,15,2);a.thwomp(142,15,2,True)
    for x in(117,121):a.enemy(3004,x*16+8,12*16,Winged=True,FlyMode=0,MoveDistance=24.)
    a.pipe(156,11,1,PipeType=4,StageName='Sub2',ExitIndex=1);return a
def roomC():
    S=rects((0,0,143,0),(0,1,63,1),(68,1,69,1),(75,1,93,1),(98,1,99,8),(104,1,115,1),(120,1,123,1),(128,1,143,1),(0,2,1,14),(2,10,5,14),(6,12,7,14),(8,14,11,14),(12,13,15,14),(16,11,17,14),(18,11,27,11),(18,13,27,14),(20,9,23,10),(24,7,27,10),(12,2,15,3),(16,2,19,2),(24,2,27,2),(32,2,35,2),(40,2,43,2),(48,2,51,7),(52,6,55,7),
        (28,13,47,14),(32,7,35,9),(40,7,43,9),(48,12,51,14),(52,13,67,14),(68,6,69,14),(70,13,75,14),(74,6,93,7),(92,13,119,14),(120,11,123,14),(124,9,127,14),(128,7,131,14),(132,2,143,14))-rects((101,0,102,0))
    V=rects((74,9,93,9),(104,3,115,3))
    a=Room('C',widen(art('C'),144),'Sub2',S,V);a.scenery();a.ledge(60,4,8.5);a.ledge(100,4,4.5);a.ledge(116,4,4.5);a.pipe(6,3,4,UseAsExitIndex=1);a.obj(6018,4*16,10*16);a.item(2024,(77,4));a.item(2003,(130,6))
    a.tile(1,*rects((68,2,69,5)));a.obj(6025,70*16+8,6*16,Direction=0)
    a.coins((9,12),(10,12),(33,11),(34,11),(41,5),(42,5),(25,5),(61,4),(62,4),(71,11),(72,11),(75,4),(76,4),(83,4),(84,4),(91,4),(92,4),(121,4),(122,5),(125,7),(126,7),(101,3),(102,3),(117,3),(118,3))
    a.thwomp(30,4.6);a.thwomp(38,4.6);a.thwomp(54,6,3,True);a.thwomp(92.5,6,1,True);a.thwomp(79,15,2);a.thwomp(84,15,2);a.thwomp(89,15,2)
    for x,y in((106.5,7.8),(109,8.6),(111.8,8.6),(114.3,7.8)):a.thwomp(x,y)
    a.pipe(101,1,4,PipeType=4,StageName='Sub3',ExitIndex=1);return a
def roomD():
    a=Room('D',goal(),'Sub3',rects((0,0,31,1),(0,2,1,14),(24,2,31,14),(2,13,23,14),(2,9,23,9)));a.scenery();a.ledge(2,22,8.5)
    a.pipe(3,11,3,PipeType=4,StageName='',ExitIndex=9,UseAsExitIndex=1);a.pipe(22,11,2,PipeType=4,StageName='Sub4',ExitIndex=1,UseAsExitIndex=2);a.pipe(12,3,4)
    a.obj(6018,13*16,13*16);a.obj(6028,13*16,7*16+8);a.obj(6023,13*16,6*16,PairIndex=1,StageName='Sub4');a.enemy(3002,17*16,13*16);return a
def roomE():
    a=Room('E',redroom(),'Sub4',rects((0,0,31,1),(0,2,1,14),(2,13,31,14),(7,6,10,8),(7,9,11,9),(16,6,31,12),(20,5,31,5),(24,2,31,4)));a.scenery()
    a.pipe(4,3,4,UseAsExitIndex=1,PipeType=4,StageName='Sub3',ExitIndex=2);a.obj(6023,4*16,13*16,PairIndex=1,StageName='Sub3',Locked=True);a.ev.append(dict(Type=6009,X=56.,Y=168.,Text='EXIT',Scale=1,Color=0xFFFFFF,Shadow=True))
    a.coins((13,7),(14,8),(21,3),(22,3));a.thwomp(13.5,5);return a
if __name__=='__main__':
    themes();A=[roomA(),roomB(),roomC(),roomD(),roomE()];S=[(2*16,12*16),(5*16,12*16),(7*16,11*16),(5*16,12*16),(5*16,12*16)]
    for i,b in enumerate((roomA(),roomB(),roomC(),roomD(),roomE())):b.name=None;write('ec%d'%i,'test',[b],[S[i]],out='C:/mvr_video/work/ec%d.sfmb_map'%i)
    write('Entangled Citadel (recreation)',"TheLBcats (recreated from the author's own video)",A,S,time=800)
