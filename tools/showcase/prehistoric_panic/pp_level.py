"""write the Prehistoric Panic level (Revival / Demo 2.1 file) from the recovered layout and pieces"""
import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np,pickle,base64,zlib,msgpack,os
from PIL import Image
from scipy import ndimage as nd
from scipy.signal import fftconvolve
import pp_layout as L,autotile as AT
from pp_model import cells
from pp_wall import TEX
from pp_read import W as VW,C as VC,OX
from pp_fix import fix
import contextlib,io
OUT='C:/mvr_video/out/levels/Prehistoric Panic.sfmb_map';D='C:/mvr_video/work/pp/'
R0,ROWS,PAGES=6,32,6;WT=PAGES*16;DY=R0*16                    # the video shows the lowest 25 of the stage's 32 rows
FX=lambda p:np.dstack([fix(p[...,:3]),p[...,3]])
def peel(p,rows=None,n=2):
    """take off the rim that is still mixed with the green behind"""
    p=p.copy();rows=rows or p.shape[0]
    for _ in range(n):
        m=p[...,3]>0;rim=m&~nd.binary_erosion(m,np.ones((3,3)));r,g,b=p[...,0],p[...,1],p[...,2]
        bad=rim&(g>np.maximum(r,b)+14);bad[rows:]=False;p[bad]=0
    lb,k=nd.label(p[...,3]>0,np.ones((3,3)));z=nd.sum(p[...,3]>0,lb,range(1,k+1));p[lb!=1+int(np.argmax(z))]=0
    ys,xs=np.nonzero(p[...,3]);return p[ys.min():ys.max()+1,xs.min():xs.max()+1]
DEC={k:v[0] for k,v in pickle.load(open(D+'decor.pkl','rb')).items() if not k.startswith('flower')}
CR={k:v[0] for k,v in pickle.load(open(D+'crea.pkl','rb')).items()}
FL=pickle.load(open(D+'flowers.pkl','rb'))
def places():
    """every copy of a piece of scenery: normalised squared difference over the whole map"""
    f=D+'decplaces.pkl'
    if os.path.exists(f):return pickle.load(open(f,'rb'))
    H=VW.shape[0];O={}
    for n,p in DEC.items():
        O[n]=[]
        for flip in(0,1):
            q=p[:,::-1] if flip else p;m=(q[...,3]>0)*1.;s=np.zeros((H-q.shape[0]+1,VW.shape[1]-q.shape[1]+1))
            cc=lambda a,k:fftconvolve(a,k[::-1,::-1],'valid')
            seen=(VC>0)*1.
            for c in range(3):
                t=q[...,c]*m;v=VW[...,c].astype(float)*seen;s+=cc(v*v,m)-2*cc(v,t)+cc(seen,t*q[...,c])
            nseen=cc(seen,m);e=np.sqrt(np.maximum(s,0)/np.maximum(nseen,1));e[nseen<m.sum()*.7]=999
            while True:
                y,x=np.unravel_index(e.argmin(),e.shape)
                if e[y,x]>46:break
                O[n].append((round(float(e[y,x]),1),x-OX,int(y),flip));e[max(0,y-8):y+9,max(0,x-8):x+9]=999
        b=[];                                       # a symmetric piece also matches mirrored: keep the better one
        for c in sorted(O[n]):
            if all(abs(c[1]-o[1])>8 or abs(c[2]-o[2])>8 for o in b):b.append(c)
        O[n]=b
    pickle.dump(O,open(f,'wb'));return O
PL=places()
for n in('curl','patch'):PL[n]=PL[n][:1]
PL['bush']+=[(0,752,48,0),(0,976,288,0)];PL['sign']+=[(0,817,16,0)]          # half hidden by the score or a plant: found by hand
def pic(n,p):
    q=np.clip(p+.5,0,255).astype(np.uint8);q[q[...,3]<128]=0;return dict(ID=n,Width=q.shape[1],Height=q.shape[0],DataType='ZippedBase64',Data=base64.b64encode(zlib.compress(q[::-1].tobytes(),9)).decode())
def ground():
    """tile numbers of all ground cells (level rows), and the overlay pictures where grass meets bare rock"""
    g={(x,y+R0) for x,y in L.g}|{(x,y) for x in range(30,40) for y in range(0,R0)}|{(x,ROWS-1) for x,y in L.g if y==24}
    g|={(x,y+R0) for x in range(80,86) for y in range(8,16)}|{(x,y+R0) for x in range(80,WT) for y in range(22,26)}
    T=[0]*(WT*ROWS)
    for x,y in g:T[y*WT+x]=121
    S=AT.shape(T,WT,ROWS,47);B={v+k:b for b,v in AT.BASE.items() for k in range(3)};t={}
    for x,y in g:i=S[y*WT+x];t[x,y]=AT.BASE[246] if B.get(i,i)==246 else B.get(i,i)
    K,_=cells();K[32,10]=(('b',9,0),0);cap=[]
    for (x,y),(k,e) in K.items():
        c=(x,y+R0)
        if not k or x>=78:continue                       # the last two columns were cut by the picture's edge
        if k[0]=='b':t[c]=k[1]
        elif k[0]=='c':cap.append((x,y,k[1]))
        elif k[0]=='f':t[c]=AT.BASE[246]+k[2] if e<100 else AT.BASE[246]
        elif t[c]==k[1] or B.get(t[c])==k[1]:t[c]=AT.BASE[k[1]]+k[2] if k[1] in AT.BASE and k[2] else k[1]
        else:t[c]=k[1]
    e=AT.BASE;t[78,8+R0]=242;t[78,9+R0]=e[245];t[78,10+R0]=e[246];cap.append((78,10,'lv'))          # read by eye at the right edge
    for y in range(11,15):t[78,y+R0]=24
    t[78,15+R0]=40
    for x in range(79,85):t[x,15+R0]=41
    t[85,15+R0]=42
    for y in range(11,15):t[85,y+R0]=26
    t[85,10+R0]=e[246];cap.append((85,10,'rv'))                                     # its far side: mirrored
    for c in((62,20),(62,21),(63,20),(63,21)):t[c[0],c[1]+R0]=AT.BASE[246]
    return t,cap
def walls():
    w=np.load(D+'wall.npy');a=np.zeros((ROWS*16,WT*16,4));a[DY:DY+400,:1280]=w
    end=np.dstack([TEX.astype(float),np.full((16,16),255.)])          # past the last column seen: closed off plainly
    for x in range(79,86):
        for y in range(0,R0+8):a[y*16:y*16+16,x*16:x*16+16]=end
    a[:DY+128,79*16,:3]=(12,8,4);a[:DY+128,86*16-1,:3]=(12,8,4)
    a[DY+256:DY+352,1279,:3]=(12,8,4)
    for y in range(R0):a[y*16:y*16+16,:1280]=w[:16]                    # up out of the picture, as they leave it
    a[DY+400:DY+416,:1280]=w[384:400]
    F=lambda x,y:L.wall.get((x,max(y,0)))=='F';T16=np.dstack([TEX.astype(float),np.full((16,16),255.)])
    top={(x+i,y) for x,n,y in L.semi for i in range(n)}
    for x,y in L.g|top:                                       # what shows through a rounded corner of the ground in front of a wall
        for dx,dy in((-1,-1),(1,-1),(-1,1),(1,1)):
            if ((x+dx,y) in L.g and (x,y+dy) in L.g):continue
            if F(x+dx,y) or F(x,y+dy):
                ys=slice(0,4) if dy<0 else slice(12,16);xs=slice(0,4) if dx<0 else slice(12,16)
                if (F(x+dx,y) and F(x,y+dy)) or (F(x+dx,y) and (x,y+dy) in L.g) or (F(x,y+dy) and (x+dx,y) in L.g) or F(x+dx,y+dy):a[DY+y*16+ys.start:DY+y*16+ys.stop,x*16+xs.start:x*16+xs.stop]=T16[ys,xs]
    return FX(a)
def build(out=OUT,note=True):
    t=np.zeros((ROWS,WT),np.uint16);G,cap=ground();tex={};ev=[];en=[];tpl=[];mo=[];it=[]
    for (x,y),i in G.items():t[y,x]=i
    def art(n,p):tex.setdefault(n,p)
    def put(n,x,y,front=False,flip=0):           # x, y: the top left corner in video-level pixels
        h,w=tex[n].shape[:2];e=dict(Type=6040,X=float(x+w/2),Y=float(y+h+DY),PixelArtID=n,Scale=1,IsFront=front)
        if flip:e['FlipH']=True
        ev.append(e)
    A=walls();cw,ch=160,128                       # the brown walls, in pieces
    for y in range(0,ROWS*16,ch):
        for x in range(0,WT*16,cw):
            p=A[y:y+ch,x:x+cw];ys,xs=np.nonzero(p[...,3])
            if len(ys)==0:continue
            y0,y1,x0,x1=ys.min(),ys.max()+1,xs.min(),xs.max()+1;n=f'Wall_{x//cw}_{y//ch}';art(n,p[y0:y1,x0:x1]);put(n,x+x0,y+y0-DY)
    for sx,n,y in L.semi:
        for i in range(n):
            x=sx+i;l=(x-1,y) in L.g;r=(x+1,y) in L.g;t[y+R0,x]=58 if i==0 and not l else 60 if i==n-1 and not r and x+1<80 else 59
    for l,k in((L.donut,64),(L.flip,152),(L.quest,2),([(57,16)],1)):
        for x,y in l:t[y+R0,x]=k
    for n in('vine','rock','bones','curl','fern','ball','bush','patch','sign','shell'):
        p=FX(DEC[n]);p=p[2:] if n=='vine' else p;art(n,p)
        for e,x,y,f in PL[n]:
            if n!='shell':put(n,x,y+(2 if n=='vine' else 0),n=='patch',f)
    P4=__import__('pp_model').CAP;N={'t>':'GrassStartsTop','t<':'GrassEndsTop','l^':'GrassEndsLeft','lv':'GrassStartsLeft','r^':'GrassEndsRight','rv':'GrassStartsRight'}
    for x,y,k in cap:
        if (x,y)==(32,10):continue
        art(N[k],np.dstack([fix(P4[k]),np.full((16,16),255.)]));put(N[k],x*16,y*16,True)
    fl=[]
    harmless=dict(CanHurtPlayer=False,CanBeEaten=False,OnStomp=0,OnHitSpinJump=0,OnHitFireBall=3,OnHitIceBall=2,OnHitBoomerang=3,OnHitShell=3,OnHitObject=3)
    # plants: the stalk ends where the flower starts when the head is highest; a patch of ground hides what comes out below
    import pp_plant2 as PP
    sheet=np.asarray(Image.open('C:/mvr_video/out/SMW/Sprite/TilePrehistoric.png').convert('RGBA')).astype(float)
    def view(x0,y0,w,h):                          # ground and wall as they stand behind (level px, all rows)
        o=np.zeros((h,w,4))
        for j in range(h):
            for i in range(w):
                X,Y=x0+i,y0+j;o[j,i]=A[Y,X] if A[Y,X,3] else 0;k=int(t[Y//16,X//16])
                if k:
                    s=sheet[k//16*16+Y%16,k%16*16+X%16]
                    if s[3]:o[j,i]=s
        return o
    for i,(cx,lo,ft) in enumerate(((528,167,176),(768,359,368),(1008,287,320)),1):
        need=ft+6-(lo-35);H=34+need
        for k in range(8):
            p=PP.plant(k,balls=9)[:H];q=p.copy();q[:37]=peel(np.dstack([p[:37,:,:3],p[:37,:,3]]),26,1) if 0 else p[:37];art(f'Plant{i}_{k}',FX(q))
        tpl.append(dict(ID=f'Plant{i}',Behavior=3,FlyStyle=7,FlyAngle=90.0,FlySpeed=0.6,FlyDistance=35.0,HitBoxWidth=22,HitBoxHeight=H-6,CanHurtPlayer=True,AbleToFlip=False,CanBeEaten=False,OnStomp=1,OnHitSpinJump=1,
            PixelArtID=','.join(f'Plant{i}_{k}' for k in range(8)),PixelArtDelay=8))
        en.append(dict(Type=3068,TemplateID=f'Plant{i}',X=float(cx),Y=float(lo+need+DY)))
        bot=lo+need+2;v=view(cx-16,ft+DY,32,bot-ft)              # the flower opens with the mouth: an enemy like the plant, so both keep the same clock
        for k in('open','closed'):
            f=FX(FL[k]);q=v.copy();q[:16]=0;m=f[...,3]>0;q[:32][m]=f[m];art(f'Flower{i}_{k}',q)
        fl.append((i,cx,bot))
    for i,cx,bot in fl:
        tpl.append(dict(ID=f'Flower{i}',Behavior=0,HitBoxWidth=2,HitBoxHeight=2,AbleToFlip=False,PixelArtID=f'Flower{i}_open,Flower{i}_closed',PixelArtDelay=8,**harmless))
        en.append(dict(Type=3068,TemplateID=f'Flower{i}',X=float(cx),Y=float(bot+DY)))
    # animals
    c=dict(rexA=2,rexB=2,babyA=2,babyB=2,egg=2,blue0=2,blue1=2)
    for n,k in c.items():q=FX(peel(CR[n],n=k));art(n,q[:,::-1] if n[:3] in('rex','bab') else q)          # the game's pictures look right
    for n in('green0','green1'):art(n,FX(CR[n]))
    tpl+=[dict(ID='Dinosaur',Behavior=2,WalkStyle=0,WalkSpeed=0.45,HitBoxWidth=14,HitBoxHeight=26,OnStomp=3,PixelArtID='rexA,rexB',PixelArtDelay=10),
        dict(ID='Baby',Behavior=2,WalkStyle=1,WalkSpeed=0.4,HitBoxWidth=14,HitBoxHeight=14,OnStomp=3,PixelArtID='babyA,babyB',PixelArtDelay=8),
        dict(ID='Egg',Behavior=0,HitBoxWidth=14,HitBoxHeight=15,OnStomp=3,PixelArtID='egg',AbleToFlip=False,TransformCondition=3,TransformConditionValue=80.0,TransformID='Baby'),
        dict(ID='BlueButterfly',Behavior=3,FlyStyle=7,FlyAngle=20.0,FlySpeed=0.25,FlyDistance=20.0,HitBoxWidth=8,HitBoxHeight=8,PixelArtID='blue0,blue1',PixelArtDelay=8,**harmless),
        dict(ID='GreenButterfly',Behavior=3,FlyStyle=7,FlyAngle=160.0,FlySpeed=0.25,FlyDistance=18.0,HitBoxWidth=8,HitBoxHeight=8,PixelArtID='green0,green1',PixelArtDelay=8,**harmless)]
    E=lambda n,x,y:en.append(dict(Type=3068,TemplateID=n,X=float(x),Y=float(y+DY)))
    for x,y in((248,176),(616,160),(808,352),(1208,192)):E('Dinosaur',x,y)
    for x,y in EGGS:put('shell',x-6,y-15);E('Egg',x,y)
    for x,y in((118,276),(662,136),(1062,226)):E('BlueButterfly',x,y)
    for x,y in((127,267),(734,326)):E('GreenButterfly',x,y)
    for ty,l in((2001,L.coins),(2028,L.clock)):it+=[dict(Type=ty,Index=(y+R0)*WT+x) for x,y in l]
    mo=[dict(Type=1003,X=1,Y=19+R0),dict(Type=1001,X=39,Y=22+R0,Direction=1,Length=4),dict(Type=1001,X=28,Y=1+R0,Direction=4,Length=8)]
    if note:ev.append(dict(Type=6032,X=1344.0+16,Y=352.0+DY,NpcType=0,Message='This is a rebuild of Prehistoric Panic, made from a video. The way from here to the goal was never shown.'))
    ev.append(dict(Type=6029,X=91*16.0,Y=352.0+DY))
    d=dict(Version="Neoarc's Mario Map v2.4",Title='Prehistoric Panic (recreation)',Creator="TheLBcats (recreated from neoarc's 2025 showcase)",GameTheme='SMW',Theme='Prehistoric',BackgroundColor=-14021,
        MaxPage=PAGES,MaxVerticalPage=2,RandomSeed=47,TileData=base64.b64encode(zlib.compress(t.astype('<u2').tobytes(),9)).decode(),Item=it,Enemy=en,EventObject=ev,MapObject=mo,Vehicle=None,Helmet=None,SubStage=None,CustomEnemyTemplate=tpl,
        Texture=[pic(n,p) for n,p in tex.items()],Design=dict(Camera=dict(X=0.0,Y=256.0),PlayBot=dict(X=24.0,Y=415.0)),NextStageName='',CanGoBack=True,InitialShape=-1,Environment=0,AbilityFlag=0x2b3)
    open(out,'wb').write(b"Neoarc's bJson v0.1|"+msgpack.packb(d));return d,t
EGGS=[(216,240),(888,320),(1128,192)]
if __name__=='__main__':
    d,t=build();print(len(d['EventObject']),'objects',len(d['Texture']),'pictures',len(d['Enemy']),'enemies');[print(k,v) for k,v in PL.items()]
