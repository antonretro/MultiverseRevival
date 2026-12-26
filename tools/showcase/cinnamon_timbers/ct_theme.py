import numpy as np,pickle,json,os
from PIL import Image
from scipy import ndimage as nd
import ct_layout as L
W=np.asarray(Image.open('sharp_world.png')).astype(float);u8=lambda q:np.clip(q+.5,0,255).astype(np.uint8)
YI='C:/Users/Anthony/Downloads/Multiverse Revival/Data/Styles/YoshiIsland DEMO2/Sprite/';OUT='C:/mvr_video/out/YoshiIsland DEMO2';os.makedirs(OUT+'/Sprite',exist_ok=True);os.makedirs(OUT+'/ThemeAddOns',exist_ok=True)
# --- pumpkins: 3 x 3 pieces and the stem, median over the clean 4 x 4 / 4 x 2 / 2 x 4 / 2 x 2 ones
P={};G=[c for c in L.crates if c not in((60,5,4,4),(62,3,2,2),(152,9,4,4),(154,7,2,2),(120,7,4,2),(124,7,4,2),(128,7,4,2),(44,7,2,2),(46,5,4,4),(16,5,4,4),(16,9,4,4))]
def add(k,x,y):
    a=W[y:y+16,x:x+16]
    if a.shape==(16,16,3):P.setdefault(k,[]).append(a)
for cx,cy,w,h in G:
    for r in range(h):
        for c in range(w):add((2 if r==h-1 else 0 if r==0 else 1,2 if c==w-1 else 0 if c==0 else 1),(cx+c)*16,(cy+r)*16)
    add('stem',cx*16+w*8-8,cy*16-12)
def merge(A):
    A=np.stack(A);med=np.median(A,0);q=(np.abs(A-med).sum(3)<70).mean((1,2));A=A[q>=np.quantile(q,.4)];med=np.median(A,0)
    for _ in range(4):
        ok=np.abs(A-med).sum(3)<48;med=np.where(ok.sum(0)[...,None]>0,(A*ok[...,None]).sum(0)/np.maximum(ok.sum(0),1)[...,None],med)
    return med,ok.mean(0)
pc={k:merge(v) for k,v in P.items()}
def cutside(a,sides):
    dark=a.sum(2)<130;fr=~dark;lab,n=nd.label(fr);ids=set()
    for s in sides:ids|=set(lab[{'t':np.s_[0,:],'b':np.s_[15,:],'l':np.s_[:,0],'r':np.s_[:,15]}[s]])
    return ~np.isin(lab,list(ids-{0}))
big=np.zeros((48,48,3))
for (r,c),(a,_) in ((k,v) for k,v in pc.items() if k!='stem'):big[r*16:r*16+16,c*16:c*16+16]=a
orange=(big[...,0]>195)&(big[...,1]>60)&(big[...,2]<150);core=nd.binary_closing(np.pad(orange,6),iterations=4)[6:-6,6:-6];core[8:40,8:40]=1;alpha=nd.binary_dilation(core,iterations=1)|(core)
bl=big.sum(2)<150;alpha|=bl&nd.binary_dilation(core,iterations=2)
st=pc['stem'][0];gr=(st[...,1]>st[...,0]+15)&(st[...,1]>60);sa=nd.binary_dilation(nd.binary_opening(gr),iterations=1)&((st.sum(2)<150)|gr)|gr
def pal(X4,k,seed=5):
    m=X4[...,3]>0;X=X4[m][:,:3];rng=np.random.default_rng(seed);C=[X[X.sum(1).argmin()]]
    while len(C)<k:
        d=np.min([((X-c)**2).sum(1) for c in C],0);C.append(X[rng.choice(len(X),p=d/d.sum())])
    C=np.array(C)
    for _ in range(25):
        i=((X[:,None]-C[None])**2).sum(2).argmin(1);C=np.array([X[i==j].mean(0) if (i==j).any() else C[j] for j in range(k)])
    o=X4.copy();o[m,:3]=C[((X[:,None]-C[None])**2).sum(2).argmin(1)];return o
b4=pal(np.dstack([big,alpha*255]),13);s4=pal(np.dstack([st,sa*255]),5)
cr=np.asarray(Image.open('C:/Users/Anthony/Downloads/SFMB-DEMO2.1/Resources/Sprite/Crate.png').convert('RGBA')).copy()
cr[0:48,64:112]=u8(b4);cr[0:16,112:128]=u8(s4);Image.fromarray(cr).save(OUT+'/Sprite/CrateCinnamon.png')
# --- tiles
g,o=pickle.load(open('ct_tiles.pkl','rb'));T=np.asarray(Image.open(YI+'TileAutumn.png').convert('RGBA')).copy()
def put(i,t):
    t=u8(t);t[t[...,3]<128]=0;T[i//16*16:i//16*16+16,i%16*16:i%16*16+16]=t
for i,t in g.items():put(i,t)
bot=lambda b,s,t:np.where((np.arange(16)[:,None,None]>8),g[{'l':248,'m':249,'r':250}[s]],t)
S=lambda p,sub:[0x37,0x38,0x39,0x47,0x48,0x49,0x57,0x58,0x59,0x67,0x68,0x69][p]+3*sub
for sub in(0,1):
    for p in range(9):put(S(p,sub),o['D',p])
    for p,s in((9,'l'),(10,'m'),(11,'r')):put(S(p,sub),bot(0,s,o['D',p-3]))
for p,i in enumerate((8,9,10,24,25,26,40,41,42)):put(i,o['W',p])
# marimba blocks: four colours, median over every clean copy in the video, in row 16
M4=np.zeros((16,256,4),np.uint8)
MR=pickle.load(open('mar.pkl','rb'));PICK={0:(0,3,5),1:(0,3,4),2:(0,1,3),3:(0,1,2)}      # upright, leaning one way, the other way
for k in range(4):
    for f,q in enumerate((0,1,0,2)):
        c=pal(np.dstack([MR[k][PICK[k][q]][1].astype(float),np.full((16,16),255.)]),9,seed=2);M4[:,(k*4+f)*16:(k*4+f)*16+16]=u8(c)
smile=pal(np.dstack([W[80:96,42*16:42*16+16],np.full((16,16),255.)]),5);T[96:112,96:112]=T[16:32,64:80]     # the white block's picture of the stock sheet at the Cloud cell
T=np.vstack([T,M4]);Image.fromarray(T).save(OUT+'/Sprite/TileCinnamon.png')
# --- sky
B=np.load('bg_final.npz')
B=dict(B);B['b']=B['b'].copy();B['b'][38:47,362:379]=B['b'][38:47,426:443]          # a leaf hid this scallop; the same one, 64 px on, is clean
# the upper clouds are scallops 16 px wide from x = 9 on; captions and leaves hid parts of some, the same scallop stands clean elsewhere
_b=B['b'].copy()
for to,fr in((0,26),(1,24),(2,25),(4,21),(5,21),(6,24),(7,25),(8,21),(9,21),(10,11),(12,21),(20,21),(22,11),(23,21),(28,14),(31,19)):
    q=[(9+16*to+i)%512 for i in range(16)];f=[(9+16*fr+i)%512 for i in range(16)];B['b'][:62,q]=_b[:62,f]
for lo,hi,d in((276,281,160),(84,91,192)):B['b'][108:140,lo:hi]=_b[108:140,lo+d:hi+d]          # two of the lower ones, a few columns each
for n,k in(('Sun','a'),('Clouds','b'),('Hills','c')):Image.fromarray(B[k]).save(OUT+f'/Sprite/FarBackgroundCinnamon{n}.png')
lay=lambda n,r:dict(AutoScrollH=0.0,AutoScrollV=0.0,FixedTo=1,Name=n,ScrollRatio=r,ScrollRatioY=r,UseSameScrollRatioForXY=False)
th={k:'' for k in('BGM','BulletSprite','DisplayName','EffectSprite','EnemySprite','HelmetSprite','HudSprite','ItemSprite','LiquidSprite','MapObjectSprite','NPCSprite','PipeSprite','TileSprite','VehicleSprite')}
th.update(Name='Cinnamon',Background='',BgColor='Cinnamon',CrateSprite='Cinnamon',DisplayName='Cinnamon Timbers',DisplayOrder=40,Environment=0,FixBumpyGroundContactPoints=True,Layers='CinnamonSun,CinnamonClouds,CinnamonHills')
json.dump({"_credit":"Cinnamon Timbers theme by TheLBcats, recovered from neoarc's showcase video of 2025-02-03 (tools/showcase).","GameThemeDefinitions":{"BgColorDefinition":[{"Name":"Cinnamon","Color":105<<16|23<<8|13}],"BgLayerDefinition":[lay('CinnamonSun',0.0),lay('CinnamonClouds',0.33),lay('CinnamonHills',0.66)],"ThemeDefinition":[th]}},open(OUT+'/ThemeAddOns/CinnamonTimbers.json','w'),indent=1)
im=Image.new('RGB',(1300,560),(60,90,200));t=Image.fromarray(T).resize((512,544),0);im.paste(t,(0,0),t);t=Image.fromarray(cr[:48,:128]).resize((768,288),0);im.paste(t,(520,0),t)
k=pickle.load(open('kit_final.pkl','rb'))['art']['sign'];t=Image.fromarray(u8(k),'RGBA').resize((252,240),0);im.paste(t,(540,300),t);im.save('theme.png')
