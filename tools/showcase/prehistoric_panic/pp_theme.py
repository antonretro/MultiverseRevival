"""Prehistoric theme for the SMW style: tile sheet, background, add-on file"""
import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np,json,os,shutil
from PIL import Image,ImageDraw
from scipy import ndimage as nd
from pp_fix import fix
from pp_model import shapes,alpha,OPEN,R,G
from pp_wall import TEX
import autotile as AT, pp_layout as L
from pp_read import W,C,OX
SM='C:/mvr_video/dz/Resources/GameThemes/SMW/';OUT='C:/mvr_video/out/SMW/'
for d in('Sprite','ThemeAddOns'):os.makedirs(OUT+d,exist_ok=True);os.makedirs(SM+d,exist_ok=True)
u8=lambda q:np.clip(np.asarray(q)+.5,0,255).astype(np.uint8)
def tile(a,m=None):
    q=np.zeros((16,16,4));q[...,:3]=fix(a);q[...,3]=255 if m is None else np.asarray(m)*255.;q[q[...,3]<128]=0;return u8(q)
# grass ledges: left end, middle, right end, median over every copy
def med(c):return np.median(np.stack([W[y*16:y*16+16,OX+x*16:OX+x*16+16].astype(float) for x,y in c]),0)
X,Y=np.arange(16)[None]*np.ones((16,1)),np.arange(16)[:,None]*np.ones((1,16))
SEMI=dict(l=med([(18,7),(18,11),(39,14),(45,22),(63,12)]),m=med([(19,7),(20,11),(21,11),(22,11),(13,15),(14,15),(15,15),(36,10),(37,10)]),r=med([(20,7),(17,15),(41,18),(50,22),(53,12)]))
def body(p):
    a=TEX.astype(float).copy();r,c=divmod(p,3);k=(12,8,4)
    if c==0:a[:,0]=k
    if c==2:a[:,15]=k
    if r==2:a[15]=k
    return a
def sheet():
    T=np.asarray(Image.open(SM+'Sprite/TileOverworld.png').convert('RGBA')).copy()
    def put(i,t):T[i//16*16:i//16*16+16,i%16*16:i%16*16+16]=t
    S=shapes()
    for i,t in S.items():put(i,tile(t,alpha(OPEN[i]) if i in OPEN else None))
    for b,v in AT.BASE.items():                                 # the variants keep the corner of their shape
        if b in OPEN:
            for k in range(3):put(v+k,tile(S[v+k],alpha(OPEN[b])))
    for i,t in R.items():
        put(i,tile(t,{8:X+Y>=3,10:(15-X)+Y>=3,40:X+(15-Y)>=3,42:(15-X)+(15-Y)>=3}.get(i)))
    put(58,tile(SEMI['l'],X+Y>=2));put(59,tile(SEMI['m']));put(60,tile(SEMI['r'],(15-X)+Y>=2))
    for r,b in enumerate((74,90,106)):
        for c in range(3):put(b+c,tile(body(r*3+c if r<2 else 6+c)))
    v=lambda b:tile(S[b],alpha(OPEN[b]) if b in OPEN else None)
    put(121,v(243));put(122,v(244));put(123,v(242));put(124,v(243))          # the stock sheet's preview corners
    return T
def background():
    z=np.load('C:/mvr_video/work/pp/bgparts.npz');rc,idx,t,dx,dy=z['rc'],z['idx'],z['t'],int(z['dx']),int(z['dy']);H=512;U=96
    out=np.zeros((H,512,3));pink=np.array([238,190,186.]);out[:]=pink
    stock=lambda y,x:rc[y-dy][:,(x-dx)%512]
    xs=np.arange(512);out[U+dy:]=rc[np.arange(U+dy,H)-U-dy][:,(xs-dx)%512]
    sky=np.isin(idx,(0,1,2,5));sky[:100]=True;sky[idx<0]=False;sky[:112][idx[:112]<0]=True;sky[:100]=True;sky[130:]&=~nd.binary_dilation(np.zeros_like(sky[130:]))
    lab,n=nd.label(sky);big=np.isin(lab,[i for i in range(1,n+1) if (lab==i).sum()>60]);top=idx.shape[0]
    big[:,:]&=True;near=nd.distance_transform_edt(~big)
    col={0:pink,1:(184,216,226),2:(163,199,232),5:(96,124,180)}
    for y in range(top):
        for x in range(512):
            if big[y,x]:out[U+y,x]=col.get(int(idx[y,x]),pink) if y>=80 and idx[y,x]>=0 else pink
            elif near[y,x]<=4.2:out[U+y,x]=(8,110,70) if near[y,x]<=2.2 else (14,85,47) if near[y,x]<=3.2 else (4,145,29)
            elif y<dy:out[U+y,x]=(4,145,29)
    g=(out[...,1]>out[...,0]+40)&(out[...,2]<140);l,n=nd.label(g[:240])
    for i in range(1,n+1):
        if (l==i).sum()<300:out[:240][l==i]=pink
    return np.roll(out,-14,1),big,idx                           # the video's map starts 28 px left of the level: half of it here
if __name__=='__main__':
    T=sheet();Image.fromarray(T).save(OUT+'Sprite/TilePrehistoric.png')
    B,big,idx=background();Image.fromarray(u8(fix(B))).save(OUT+'Sprite/FarBackgroundPrehistoric.png')
    th={k:'' for k in('BGM','BulletSprite','DisplayName','EffectSprite','EnemySprite','HelmetSprite','HudSprite','ItemSprite','LiquidSprite','MapObjectSprite','NPCSprite','PipeSprite','TileSprite','VehicleSprite','CrateSprite')}
    c=fix(np.array([238,190,186.])).round().astype(int)
    th.update(Name='Prehistoric',Background='',BgColor='Prehistoric',DisplayName='Prehistoric Panic',DisplayOrder=40,Environment=0,FixBumpyGroundContactPoints=True,Layers='Prehistoric')
    json.dump({"_credit":"Prehistoric Panic theme by TheLBcats, recovered from neoarc's showcase video of 2025-02-03 (tools/showcase).","GameThemeDefinitions":{"BgColorDefinition":[{"Name":"Prehistoric","Color":int(c[0])<<16|int(c[1])<<8|int(c[2])}],
      "BgLayerDefinition":[dict(AutoScrollH=0.0,AutoScrollV=0.0,FixedTo=1,Name='Prehistoric',ScrollRatio=0.5,ScrollRatioY=1.0,UseSameScrollRatioForXY=False)],"ThemeDefinition":[th]}},open(OUT+'ThemeAddOns/PrehistoricPanic.json','w'),indent=1)
    for f in('Sprite/TilePrehistoric.png','Sprite/FarBackgroundPrehistoric.png','ThemeAddOns/PrehistoricPanic.json'):shutil.copy(OUT+f,SM+f)
    o=Image.new('RGB',(1560,1060),(200,60,200));i=Image.fromarray(T).resize((1024,1024),0);o.paste(i,(0,0),i);o.paste(Image.fromarray(u8(fix(B))),(1034,0));z=np.load('C:/mvr_video/work/pp/bgparts.npz')['t'];o.paste(Image.fromarray(u8(fix(np.roll(z,-14,1)))),(1034,520));o.save('C:/mvr_video/work/m.png')
    P=np.load('C:/mvr_video/work/pp/pos.npy');print('lowest camera',P[:,1].max(),'bg colour',c)
