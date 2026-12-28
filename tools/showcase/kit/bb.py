"""Boney Badlands, from the author's own HD video ("3 Levels From Me", 2023). Every picture is put together from the clean pieces of bbkit.py on the
16 pixel grid; blasters, cannons, fire faces and the swinging fire are creatures, the quicksand is a deadly liquid that is drawn in front of them.
Areas: desert 1 | the four cave rooms side by side | desert 2 | dark tower | desert 3"""
import sys;sys.path[:0]=['C:/mvr_video/work/kit']
from kb import *
import pixel,pickle,random
from bbfind import lib
from bbgrid import DR
pixel.clean=lambda A,**k:(A,A.shape[0]*A.shape[1]//256)
Y='C:/mvr_video/yt/l3/';G=lib();F=pickle.load(open(Y+'found.pkl','rb'));W=rects;W_,LOG,CLOCK=16,64,2028
FLY=3;SZ=dict(b2=2,b2c=2,b4=4,b4c=4,b6c=6,b8c=8)
M={n:None for n in DR}
def raw(n,x,y,w,h):
    if M[n] is None:M[n]=np.load(Y+n+'.npz')['m']
    return M[n][y:y+h,x:x+w].astype(np.uint8)
def rgba(p,a=None):return np.dstack([p,np.full(p.shape[:2],255,np.uint8) if a is None else a*np.uint8(255)])
def sheet(n,i):
    j=json.load(open(SM+f'Sprite/{n}.sprite',encoding='utf-8-sig'))['Frames'][i]['Rect'].split();a=list(map(int,j));return np.asarray(Image.open(SM+f'Sprite/{n}.png').convert('RGBA').crop((a[0],a[1],a[2]+1,a[3]+1)))
def tile(i,s='TileOverworld'):return np.asarray(Image.open(SM+f'Sprite/{s}.png').convert('RGBA').crop((i%16*16,i//16*16,i%16*16+16,i//16*16+16)))
def big(p,k=2):return p.repeat(k,0).repeat(k,1)
def lum(p):
    from crisp import crisp
    return crisp([p],15)[0]

class Room:
    """a picture (RGBA) built from pieces, and what is solid in it; everything in tiles"""
    def __init__(s,w,h=15,wall=None):s.w,s.h=w,h;s.P=np.zeros((h*16,w*16,4),np.uint8);s.solid=set();s.semi=set();s.sand=set();s.lava=set();s.logs=set();s.late=[];s.g=set();s.wall=wall
    def px(s,p,x,y):
        x,y=int(round(x)),int(round(y));h,w=p.shape[:2];x0,y0,x1,y1=max(0,x),max(0,y),min(s.w*16,x+w),min(s.h*16,y+h)
        if x1<=x0 or y1<=y0:return
        q=p[y0-y:y1-y,x0-x:x1-x];a=q[...,3]>127;s.P[y0:y1,x0:x1][a]=q[a]
    def put(s,n,x,y):s.px(G[n] if isinstance(n,str) else n,x*16,y*16)
    def bricks(s,cells):
        for x,y in cells:s.px(rgba(G['wall'][:,(x%2)*16:(x%2)*16+16,:3]),x*16,y*16)
    def stones(s,cells,seed=3):
        """the tower's big stones: rows of 1 to 3 tiles wide, made from the single stone"""
        L=G['lump'];r=random.Random(seed);c=set(cells)
        for y in sorted({y for x,y in c}):
            x=-r.randrange(3)
            while x<s.w:
                n=r.choice((1,2,3,3,2));p=np.concatenate([L[:,:8]]+[L[:,6:10]]*(4*(n-1))+[L[:,8:]],1)
                for k in range(n):
                    if (x+k,y) in c:s.px(p[:,k*16:k*16+16],(x+k)*16,y*16)
                x+=n
    def ground(s,*R):s.g|={c for c in W(*R) if 0<=c[0]<s.w and 0<=c[1]<s.h}
    def lay(s):
        f=lambda x,y:(x,y) in s.g or x<0 or x>=s.w or y<0 or y>=s.h
        for x,y in s.g:                                      # quarter by quarter, so thin pieces get all their edges
            u,d,l,r=not f(x,y-1),not f(x,y+1),not f(x-1,y),not f(x+1,y);p=np.zeros((16,16,4),np.uint8)
            for a,v,V in((0,u,'T'),(8,d,'B')):
                for b,h,H in((0,l,'L'),(8,r,'R')):n='g'+(V if v else '')+(H if h else '');p[a:a+8,b:b+8]=G['gM' if n=='g' else n][a:a+8,b:b+8]
            s.put(p,x,y)
        s.solid|=s.g
    def blocks(s,L):
        for n,x,y in L:s.put(n,x,y);s.solid|={(a,b) for a,b in W((x,y,x+SZ[n]-1,y+SZ[n]-1)) if 0<=a<s.w and 0<=b<s.h}
    def stone(s,n,x,y):s.put(n,x,y);s.solid|=W((x,y,x+G[n].shape[1]//16-1,y))
    def fill(s,*R):
        c={c for c in W(*R) if c[0]<s.w and c[1]<s.h};s.sand|=c
        for x,y in c:s.put('sand',x,y)
    def palm(s,n,cx,row,foot):
        p=G[n];t=G['trunk'];y=row*16+10
        while y<foot*16:s.px(t[:foot*16-y],cx*16-5,y);y+=16
        s.px(p,cx*16-p.shape[1]/2,row*16);c=p.shape[1]//16;x=int(round(cx-c/2));s.semi|=W((x,row,x+c-1,row))
    def found(s,n,skip=(),lim=20,dx=0,only=None,no=()):
        """plants, rocks and bones where the video has them"""
        K=DR[n];phi=lambda x:np.interp(x,[k[0] for k in K],[k[1] for k in K]);T=[]
        for k,v in F[n].items():
            if k in skip or k.startswith('crown') or (only and k not in only):continue
            for x,y,e in v:
                if e<lim+(10 if k in('cactL','cactR','rock') else 0)+(8 if k in('hangL','ball') else 0):T.append((e-(6 if k=='hangL' else 0),k,x-phi(x),y))
        U=[]
        for e,k,x,y in sorted(T):
            h,w=G[k].shape[:2]
            if any(abs(x+w/2-a)<9 and abs(y+h/2-b)<9 or (q=='hangL' and k=='hangS' and abs(x+w/2-a)<9 and abs(y+h/2-b)<20) for a,b,q in U):continue
            U.append((x+w/2,y+h/2,k));x,y=round(x)+dx,round(y)
            if not any(abs(x/16-a)<1.2 and abs(y/16-b)<1.2 for a,b in no):s.px(G[k],x,y)
def area(R,theme,name=None,env=0,vp=1,**kw):
    """the pieces' picture as scenery; sand, lava and logs as tiles"""
    a=Area(R.P[...,:3].astype(np.float32),R.solid-R.sand-R.lava,semi=R.semi-R.solid,theme=theme,name=name,env=env,dy=1 if R.h%16==15 else 0,vpages=vp,**kw)
    m=(R.P[...,3]>0).astype(np.float32)
    for x,y in R.sand:m[y*16:y*16+16,x*16:x*16+16]=1
    a.scenery(alpha=m)
    for c,t in((R.sand,82),(R.lava,83)):
        for x,y in c:
            k=t+16 if (x,y-1) in c else t;a.tile(k,(x,y))
            if y==a.deep:a.tiles[x,y+1]=t+16
    a.tile(LOG,*R.logs);return a
def bones(a,L,ox=0):
    """small bones on the sand: in front of everything, as the sand is"""
    for n in('sb1','sb2'):a.art(n,G[n])
    for n,x,y in L:a.obj(6040,(x+ox)*16+7,y*16+15,PixelArtID=n,Scale=1,IsFront=True)
def sandbones(n,ox=0):
    K=DR[n];phi=lambda x:np.interp(x,[k[0] for k in K],[k[1] for k in K]);o=[];S=[(e,k,(x-phi(x))/16,y/16) for k in('sb1','sb2') for x,y,e in F[n].get(k,[])]
    for e,k,x,y in sorted(S):
        if e<30 and not any(abs(x-b)+abs(y-c)<1.2 for _,b,c in o):o.append((k,x,y))
    return o
# ---------------------------------------------------------------- creatures
FACE=dict(HitBoxWidth=12,HitBoxHeight=13,Behavior=FLY,FlyStyle=7,FlyAngle=90,AbleToFlip=False,OnStomp=1,OnHitSpinJump=1,OnHitFireBall=1,OnHitShell=1,OnHitObject=1,OnHitIceBall=1,CanBeEaten=False,MVR_Glow=90)
NOHIT=dict(OnStomp=1,OnHitSpinJump=1,OnHitFireBall=1,OnHitShell=1,OnHitObject=1,OnHitIceBall=1,OnHitBoomerang=1,CanBeEaten=False,AbleToFlip=False)
def cut_faces():
    """the fire face, face forward, in its two colour sets, big (video frame 655) and small (frame 151)"""
    from scipy import ndimage as nd
    def fr(i):q,r=divmod(i,330);return np.asarray(np.load(Y+f'bb{q}.npy',mmap_mode='r')[r])
    P3=np.load(Y+'mA_3.npz');k=list(P3['i']).index(655);x=79*16-P3['p'][k][0]-24;f=fr(655)[75:121,x:x+48].astype(int);m=(f[...,0]>200)&(f[...,2]<70);l,n=nd.label(m);b=1+np.argmax(nd.sum(m,l,range(1,n+1)));m=nd.binary_fill_holes(l==b);ys,xs=np.nonzero(m);f=f[ys.min():ys.max()+1,xs.min():xs.max()+1];m=m[ys.min():ys.max()+1,xs.min():xs.max()+1]
    n=32;q=np.zeros((n,n,3),int);a=np.zeros((n,n),bool);h,w=min(n,f.shape[0]),min(n,f.shape[1]);oy,ox=(n-h)//2,(n-w)//2;q[oy:oy+h,ox:ox+w]=f[:h,:w];a[oy:oy+h,ox:ox+w]=m[:h,:w]
    C=np.array([[240,68,0],[255,140,0],[248,196,0]]);i=((q[:,:,None]-C[None,None])**2).sum(3).argmin(2);out=[]
    for inv in(0,1):
        D=C if not inv else C[[2,1,0]];out.append(np.dstack([D[i],a*255]).astype(np.uint8))
    small=[p.reshape(16,2,16,2,4)[:,0,:,0] for p in out]
    return {'big':out,'small':small}
def spin(two):return [np.rot90(two[k%2],-k).copy() for k in range(4)]+[np.rot90(two[(k+1)%2],-k).copy() for k in range(4)]
def flames():
    """the turning flame under a cave ceiling: a big and a small ball of fire (video, frames 1792..1808)"""
    from scipy import ndimage as nd
    z=np.load(Y+'mB_7c.npz');T=dict(zip(z['i'].tolist(),z['p'].tolist()));o=[]
    for i in(1792,1797,1803,1808):
        q,r=divmod(i,330);f=np.asarray(np.load(Y+f'bb{q+4}.npy',mmap_mode='r')[r]);x=66*16-T[i][0]-4;p=f[32:64,x-3:x+21].astype(int);m=(p[...,0]>225)&(p[...,0]-p[...,2]>60)|(p.min(2)>200);m&=(p[...,1]>45);l,n=nd.label(m);s=nd.sum(m,l,range(1,n+1));cx=[c[1] for c in nd.center_of_mass(m,l,range(1,n+1))];cy=[c[0] for c in nd.center_of_mass(m,l,range(1,n+1))];keep=[min((k+1 for k in range(n) if s[k]>14 and (cy[k]<18)==u),key=lambda k:abs(cx[k-1]-12)) for u in(True,False)];m=nd.binary_fill_holes(np.isin(l,keep));o.append(np.dstack([p,m*255]).astype(np.uint8))
    return o
def pole(h,k=1):p=np.concatenate([tile(119),tile(135)]+[tile(151)]*-(-(h-32)//16))[:h];return big(p,k) if k>1 else p
def cannon():
    b,s=sheet('MapObject',0x84),sheet('MapObject',0x85);H=b.shape[0]+16;w=max(b.shape[1],s.shape[1]);o=np.zeros((H,w,4),np.uint8);x=(w-b.shape[1])//2;o[:b.shape[0],x:x+b.shape[1]]=b;q=o[H-s.shape[0]:,(w-s.shape[1])//2:][:,:s.shape[1]];m=s[...,3]>127;q[m]=s[m];return o
def period(dist,ticks):return round(2.92*dist/ticks,2)
def bullet():
    j=json.load(open(SM+'Sprite/Enemy.sprite',encoding='utf-8-sig'));return j
def riser(a,x,lo,hi,secs,top,kind,phase=0,shoot=None):
    """a blaster, giant blaster or cannon that comes out of the sand: its top swings between lo and hi pixels above the sand (row `top`)"""
    w,k={'Blaster':(16,1),'Giant Blaster':(32,2),'Cannon':(64,1)}[kind];d=hi-lo;L=hi+24;p=pole(L//k+(L//k)%2,k) if kind!='Cannon' else CAN
    if kind=='Cannon' and L>p.shape[0]:p=np.concatenate([p,np.repeat(p[-1:],L-p.shape[0],0)])
    if kind=='Cannon' or not shoot:parts=[(f'{kind} {lo}-{hi}{"b" if phase else ""} {secs}',p,0,None)]
    else:parts=[(f'Blaster Pole {lo}-{hi} {secs}',p[16:],16,None),(f'Bullet Blaster {lo}-{hi} {secs}',p[:16],0,shoot)]     # the muzzle by itself: what it fires leaves from there
    for n,p,dn,sh in parts:
        if n not in a.tpl:
            a.kind(n,[p],HitBoxWidth=w-2,HitBoxHeight=p.shape[0],Behavior=FLY,FlyStyle=7,FlyAngle=270 if phase else 90,FlyDistance=d,FlySpeed=period(d,secs*60),CanPlayerStandOn=not dn,CanHurtPlayer=False,**(dict(WeaponInterval=sh,MVR_Shot='Bullet',WeaponChance=100) if sh else {}),**NOHIT)
            if sh and 'Bullet' not in a.tpl:a.kind('Bullet',[BUL],Behavior=FLY,FlyStyle=1,FlyAngle=180,FlySpeed=1.6,HitBoxWidth=14,HitBoxHeight=12,OnStomp=0,CanBeEaten=True)
        a.enemy(n,(x+w/32)*16,top*16-(hi if phase else lo)+dn+p.shape[0])
def face(a,x,top,peak,secs,size='small',phase=0):
    """a fire face jumping out of the sand (row top) up to `peak` (map pixels, its middle)"""
    b=size=='big';n=('Big Fire Face' if b else 'Fire Face');r=16 if b else 8;y0=top*16+r*2+6;d=y0-r-peak;n+=f' {int(d)}' if n in a.tpl and a.tpl[n]['FlyDistance']!=d else ''
    if n not in a.tpl:a.kind(n,spin(FACES[size]),4,**dict(FACE,FlyDistance=int(d),FlySpeed=period(d,secs*60),**(dict(HitBoxWidth=24,HitBoxHeight=26) if b else {})))
    a.enemy(n,x*16,y0)
def flame(a,x):
    if 'Ceiling Flame' not in a.tpl:a.kind('Ceiling Flame',FLAME,6,FlyStyle=0,MVR_Gravity=0,WalkSpeed=0,Behavior=0,HitBoxWidth=12,HitBoxHeight=26,MVR_Glow=90,**NOHIT)
    a.enemy('Ceiling Flame',x*16+8,64)
def O(a,t,x,y,**k):a.obj(t,x*16,y*16,**k)
def cactus(a,x,y,msg,gift=0):a.art('ball',G['ball']);O(a,6052,x,y,PixelArtID='ball',Message=msg,ItemAfterEvent=gift,Trigger=0,WordWrap=True)
# ---------------------------------------------------------------- the areas
def desert1():
    R=Room(92);R.fill((13,14,15,14),(30,12,37,14),(46,12,53,14),(62,12,77,14))
    R.palm('crownS',6.5,9,13);R.palm('crownG',10.5,7,13);R.palm('crownS',20,9,13);R.palm('crownY',40.5,6,10);R.palm('crownG',44.5,4,10);R.palm('crownYs',83.5,6,10)
    R.ground((0,13,12,14),(16,13,23,14),(24,10,29,14),(38,10,45,14),(54,12,61,14),(56,10,61,14),(78,12,85,14),(80,10,85,14));R.lay();R.found('mA_1',skip=('sb1','sb2'))
    q=raw('mA_1',56*16+12,128,32,32);R.px(rgba(q),56*16,128);R.solid|=W((56,8,57,9));R.px(SIGN,133,62)
    R.blocks([('b2',0,9),('b2',0,11),('b2',2,14),('b2',7,14),('b2',19,13),('b2',22,11),('b2',26,12),('b2',28,10),('b2',54,10),('b2',57,14),('b2',78,10),('b2',84,13),('b2',86,12),('b2',86,14)]+[('b2',88,y) for y in(5,7,9,11,13)]+[('b2',89,y) for y in(-1,1,3)]+[('b4',90,5),('b6c',90,9)])
    R.solid|={(91,y) for y in range(15)};R.logs=W((30,10,37,10),(46,10,47,10),(52,10,53,10),(62,10,77,10))
    a=area(R,'Badlands',**KW);bones(a,sandbones('mA_1'))
    a.item(2001,*[(x,6) for x in(33,34,36,37,39,40,46,47,52,53,62,63,73,74,76,77)],(43,2),(44,2),(45,2));a.item(CLOCK,(52,1));a.tile(2,(88,1));a.item(2003,(88,1))
    for x in(36,66.5,70.5,74.5):a.enemy(3001,x*16,160)
    for x,y in((14.5,175),(32.5,142),(35.5,142)):a.enemy(3007,x*16,y)
    face(a,50,12,127,2.7,'big')
    for x in(63,65.5,68,70.5,73,75.5):a.enemy(3007,x*16,142)
    cactus(a,20,9,'Advice from one background element to another...\n Do not touch the Quicksand. Like, never ever.',CLOCK)
    a.mapobj(1001,86,9,Direction=1,Length=3,PipeType=4,StageName='Sub1',ExitIndex=1,Color=3);return a
def caves():
    """four rooms side by side; a full column of rock between them holds the camera"""
    A2,A4,B6,B7=0,27,54,184;R=Room(288);R.bricks(W((0,0,287,14)))
    wall=[]
    # --- pipe room 1
    x=A2;R.fill((x+2,13,x+23,14));R.ground((x,0,x+25,1),(x,2,x+1,14),(x+24,2,x+25,14),(x+2,7,x+9,10),(x+5,6,x+9,6),(x+16,7,x+23,10),(x+16,6,x+20,6),(26,0,26,14));R.g-=W((x+2,0,x+3,1),(x+22,0,x+23,1))
    # --- pipe room 2
    x=A4;R.fill((x+2,7,x+4,7),(x+2,10,x+8,12),(x+15,0,x+19,7),(x+21,14,x+23,14));R.ground((x,0,x+14,1),(x,2,x+1,14),(x+5,6,x+9,9),(x+2,8,x+9,9),(x+20,0,x+21,8),(x+24,0,x+25,14),(x+2,13,x+20,14),(53,0,53,14));R.g-=W((x+2,0,x+3,1))
    # --- cave 1
    x=B6;R.fill((x+31,7,x+46,14),(x+61,13,x+68,14),(x+79,13,x+110,14));R.ground((x,0,x+9,1),(x+18,0,x+35,1),(x+37,0,x+40,1),(x+42,0,x+128,1),(x,6,x+1,10),(x,13,x+30,14),(183,0,183,14))
    # --- cave 2
    x=B7;R.fill((x+18,13,x+78,14));R.ground((x,0,x+103,1))
    for x in(163,164):R.px(np.dstack([np.full((32,16,3),(36,22,20),np.uint8),np.full((32,16),255,np.uint8)]),0,0) if 0 else None
    R.lay()
    for n,x in(('mA_2',A2),('mA_4',A4),('mB_6',B6)):R.found(n,skip=('sb1','sb2','ballc') if n!='mB_6' else ('sb1','sb2','ballc'),dx=x*16)
    R.found('mB_7c',skip=('sb1','sb2'),dx=B7*16);x=B7
    for k,c,r in(('hangS',88,10),('upS',90,12),('hangL',84,6),('upS',82,8),('hangS',81,4)):R.put(k,x+c,r)
    x=A2
    for c in(4,7,10,15,18,21):R.stone('gold1',x+c,11);R.stone('stone1',x+c,12)
    R.stone('stone3',x+2,6);R.stone('stone3',x+21,6);R.stone('stone6',x+10,10)
    for c in(10,15):
        for r in(7,8,9):R.put('ballY',x+c,r)
    for c in(8.2,10.2,15.2,17.2):R.px(G['rope'],int((x+c)*16),32);R.px(G['rope'],int((x+c)*16),48);R.px(G['rope'],int((x+c)*16),64);R.px(G['rope'],int((x+c)*16),80)
    for c in(7.75,16.75):R.px(ARROW,int((x+c)*16),58)
    R.logs|=W((x+10,6,x+15,6));x=A4
    for r in range(2,8):R.stone('stone1',x+14,r)
    for r in(10,11,12):R.stone('stone1',x+9,r)
    R.stone('stone6b',x+14,8);R.stone('stone3',x+2,6);R.stone('stone3b',x+21,13);R.logs|=W((x+10,6,x+13,6))
    c6=[(k,X+B6,r) for k,X,r in [('b8c',23,5),('b8c',119,2),('b6c',17,7),('b6c',47,11),('b6c',53,2),('b6c',71,2),('b6c',55,13),('b6c',111,13),('b4c',13,9),('b4c',2,6),('b4c',115,2),('b4c',117,13),('b4c',121,13),('b4c',125,13),('b4c',111,9),('b4c',69,13),('b4c',75,13),('b4c',47,7),('b2c',10,4),('b2c',11,11),('b2c',6,6),('b2c',14,2),('b2c',16,0),('b2c',113,2),('b2c',115,11),('b2c',53,13),('b2c',111,7),('b2c',51,2),('b2c',73,13),('b2c',59,11),('b2c',69,11),('b2c',47,5),('b2c',77,11)]+[('b2c',127,r) for r in(1,3,5,7,9,11)]]
    c7=[(k,X+B7,r) for k,X,r in [('b8c',2,2),('b4c',10,2),('b2c',14,2),('b2c',16,7),('b4c',14,9),('b2c',12,11),('b4c',0,13),('b4c',4,13),('b4c',8,13),('b6c',12,13),('b2c',81,2),('b4c',83,2),('b8c',87,2),('b2c',79,7),('b4c',79,9),('b2c',83,11),('b6c',79,13),('b4c',85,13),('b4c',89,13),('b4c',93,13)]+[('b2c',X,r) for X in(0,95) for r in(-1,1,3,5,7,9,11)]+[('b2c',61,r) for r in(6,8,10)]]
    half=[('b2c',c+B6,6) for c in(33,38,43)]+[('b2c',c+B6,12) for c in(86,94,102)]+[('b2c',c+B7,12) for c in(25,34,51,61)]
    R.blocks(half)
    for k,x,y in half:R.fill((x,y+1,x+1,y+1))
    R.blocks(c6+c7);R.solid-=R.sand;R.solid|=W((B7+97,0,287,14))
    for c in range(10,16):R.put('lump',B6+c,1);R.solid.add((B6+c,1))
    for c in(36,41):
        for r in(0,1):R.px(DARK,(B6+c)*16,r*16)
    R.logs|={(B6+c,6) for c in(59,60,69,70,77,78)}
    a=area(R,'BadlandsCave','Sub1',**KW);bones(a,sandbones('mA_2'),A2);bones(a,sandbones('mA_4'),A4);bones(a,sandbones('mB_6'),B6);bones(a,[(k,x,y) for k,x,y in sandbones('mB_7c')]+[('sb2',24,13),('sb1',29,13),('sb2',41,13),('sb1',50,14),('sb2',56,13),('sb1',66,14),('sb2',72,13),('sb1',77,14)],B7)
    x=A2;a.mapobj(1001,x+2,2,Direction=4,Length=3,UseAsExitIndex=1,Color=1);a.mapobj(1001,x+22,2,Direction=4,Length=3,PipeType=4,StageName='Sub2',ExitIndex=1,Color=1);a.item(2001,(x+13,3));a.item(2002,(x+13,9))
    x=A4;a.mapobj(1001,x+2,2,Direction=4,Length=3,UseAsExitIndex=2,Color=1);a.mapobj(1001,x+22,9,Direction=4,Length=10,PipeType=4,StageName='Sub3',ExitIndex=1,Color=1);O(a,6018,x+7.5,6);a.tile(2,(x+10,9));a.item(2033,(x+10,9))
    x=B6;a.mapobj(1001,x+2,11,Direction=3,Length=3,UseAsExitIndex=3,Color=1);O(a,6023,x+1.5,6,PairIndex=2,StageName='');O(a,6028,x+5,4);a.tile(2,(x+6,9),(x+118,9));a.item(2003,(x+6,9));a.item(2002,(x+118,9));O(a,6023,x+125.5,13,PairIndex=1,StageName='')
    for X,Yy,g,n in((7.5,2.4,45,6),(9.6,5.2,90,3),(13.5,3.2,90,3),(10.4,.55,-45,10)):a.enemy(3006,(x+X)*16,Yy*16+8,Length=n,Speed=0.0,InitialAngle=float(g))
    a.item(2001,*[(x+c,r) for c,r in((38,4),(39,4),(43,4),(44,4),(59,3),(59,4),(60,3),(60,4),(69,3),(69,4),(70,3),(70,4),(55,10),(56,10),(73,10),(74,10),(86,10),(87,10),(94,10),(95,10),(102,10),(103,10))]);a.item(CLOCK,(x+81,3))
    for c in(36,41):
        flame(a,x+c);a.en[-1]['Y']-=32;riser(a,x+c,30,97,3.1,7,'Blaster',c==41)
    for c,l,h,s,p in((63,47,78,5.6,0),(66,78,110,5.6,0),(81,47,78,5.6,0),(84,78,110,5.6,0),(89,47,78,3.0,0),(92,78,110,3.0,1)):riser(a,x+c,l,h,s,13,'Blaster',p)
    riser(a,x+97,44,76,5.5,13,'Cannon');riser(a,x+105,44,78,3.0,13,'Cannon',1)
    cactus(a,x+19.5,7,'Me, the background element had a hand in the development of this level...\n( I took the bullet bills out of the launchers. )')
    x=B7;O(a,6023,x+3.5,12,PairIndex=1,StageName='') if 0 else None
    O(a,6023,x+3.5,13,PairIndex=1,StageName='');O(a,6023,x+93.5,13,PairIndex=2,StageName='');a.item(2001,*[(x+c,r) for c,r in((25,10),(26,10),(34,10),(35,10),(51,10),(52,10),(66,5),(67,5),(74,5),(75,5))])
    for c in(20,23,28,32,44,46,48,56,57,66,67,74,75):flame(a,x+c)
    for c,h,s,p in((20,72,5.4,0),(23,40,5.4,0),(28,72,5.4,1),(32,80,5.4,1),(44,76,5.3,0),(46,109,5.3,0),(48,125,5.3,0)):riser(a,x+c,0,h,s,13,'Blaster',p)
    riser(a,x+37,0,64,5.4,13,'Cannon');riser(a,x+55,0,78,2.8,13,'Cannon')
    for c,p in((65,0),(67,0),(73,1),(75,1)):riser(a,x+c,0,127,5.3,13,'Giant Blaster',p)
    return a
def desert2():
    R=Room(107);R.fill((15,12,30,14),(39,12,54,14),(63,12,94,14))
    for x,y0,y1 in((35,2,10),(131,3,11),(100*16+4,2,11)):
        for y in range(y0*16,y1*16,G['pole'].shape[0]):R.px(G['pole'],x,y)
    R.ground((11,10,14,14),(31,10,38,14),(55,10,62,14),(95,10,102,14));R.lay();R.found('mA_3',skip=('sb1','sb2'))
    H=[('b2',x,11) for x in(41,46,51,65,91)];R.blocks(H)
    for k,x,y in H:R.fill((x,12,x+1,12))
    R.blocks([('b2',70,10),('b2',75,8),('b2',75,10),('b2',81,8),('b2',81,10),('b2',86,10),('b6c',6,-3),('b6c',-1,9),('b4',-1,5),('b4',2,-2),('b2',0,3),('b2',0,1),('b2',0,-1),('b2',7,8),('b2',12,0),('b2',12,11),('b2',36,11),('b2',31,14),('b2',55,14),('b2',61,13),('b6c',7,14),('b4',7,10),('b4',97,10),('b2',101,12),('b6c',100,-3),('b2',98,0),('b2',106,-1),('b2',106,1),('b2',106,3)]+[('b2',105,y) for y in(5,7,9,11,13)]);R.solid-=R.sand
    R.logs=W((15,10,16,10),(18,10,20,10),(25,10,27,10),(29,10,30,10))|{(39,10),(54,10),(63,10),(74,8),(83,8),(94,10)}
    a=area(R,'Badlands','Sub2',**KW);bones(a,sandbones('mA_3'));a.item(2001,*[(x,y) for x,y in((19,6),(20,6),(25,6),(26,6),(41,9),(42,9),(46,9),(47,9),(51,9),(52,9),(65,9),(66,9),(70,8),(71,8),(75,6),(76,6),(81,6),(82,6),(86,8),(87,8),(91,9),(92,9))]);a.item(CLOCK,(83,10))
    for x in(34,37,57.5,60.5):a.enemy(3001,x*16,160)
    for i,(c,l,h) in enumerate(((17,64,96),(28,94,126),(44,64,96),(49,96,128),(68,96,128),(73,128,160),(84,128,160),(89,96,128))):riser(a,c,l,h,5.8,12,'Blaster',0,shoot=4)
    face(a,23,12,126,2.7,'big');face(a,79,12,95,2.7,'big')
    a.mapobj(1001,5,9,Direction=1,Length=6,UseAsExitIndex=1,Color=3);a.mapobj(1001,103,9,Direction=1,Length=6,PipeType=4,StageName='Sub1',ExitIndex=2,Color=3);return a
def tower():
    """climbed from the pipe at the bottom to the pipe at the top. Row 0 of the measured rows is row 5 here"""
    r0,p,L=pickle.load(open(Y+'towgrid.pkl','rb'));D=5;H=80;R=Room(26,H);yy=lambda y:y+D
    brick=W((0,0,25,D+11),(10,D+53,15,D+56),(8,D+63,17,D+70));R.stones(W((0,0,25,H-1))-brick);R.bricks(brick)
    for x,y0,y1 in((6,62,66),(21,60,67)):
        for y in range(y0,y1+1):R.put('gM',x,yy(y))
    R.fill((0,yy(7),1,yy(64)),(24,yy(7),25,yy(64)));R.ground((0,0,25,1),(8,yy(31),17,yy(32)),(12,yy(30),13,yy(30)),(2,yy(43),11,yy(44)),(14,yy(43),23,yy(44)),(5,yy(58),20,yy(59)),(8,yy(57),17,yy(57)),(10,yy(73),15,yy(74)));R.lay()
    ok=[(k,x,y) for k,x,y,n,s in L if k!='log' and not (30<=y<=31 and k=='b2' and x in(8,12,16)) and not (y==43) and not (57<=y<=60 and k=='b2' and x in(16,19) and y<60) and not (k=='b2' and (x,y) in((8,33),(16,33),(1,65),(0,9),(5,58),(7,22))) and not (k=='b4' and y==3)]
    ok+=[('b2',8,33),('b2',16,33),('b2',12,49),('b6c',-1,3),('b6c',21,3),('b4',0,65),('b4',22,65),('b4',4,67),('b4',18,67),('b4',8,69),('b4',14,69),('b2',0,69),('b2',2,69),('b2',22,69),('b2',24,69),('b6c',0,71),('b6c',20,71),('b2',6,71),('b2',18,71),('b4',6,73),('b4',16,73)]+[('b2',x,y) for x in(1,23) for y in(55,61)]
    R.blocks([(k,x,yy(y)) for k,x,y in dict.fromkeys(ok)]);R.fill(*[(x,yy(y),x,yy(y+1)) for x in(1,24) for y in(55,61)]);R.solid-=R.sand
    for x in(6,19):R.stone('gold1',x,yy(55))
    R.logs={(x,yy(y)) for k,x,y,n,s in L if k=='log' and (x,y) not in((25,3),(23,7),(18,21),(6,55),(19,55),(3,27),(22,27),(22,26),(3,23),(22,23),(6,20))}|{(x,yy(y)) for x,y in((12,4),(13,4),(12,1),(13,1),(2,14),(23,14),(5,20),(6,20),(8,37))}
    for k,x,y in(('hangS',9,35),('hangL',14,63),('upS',12,5),('hangL',15,3),('upL',20,5),('upS',11,-1),('hangS',7,16),('upS',4,18),('hangL',19,35),('upL',9,10),('hangL',14,8),('hangL',17,9),('upS',5,6),('hangL',5,28),('hangS',2,24),('hangS',23,25),('hangL',18,26),('upL',11,41),('hangL',7,41),('hangL',15,39),('upL',19,36),('upS',7,36),('hangL',17,53),('hangL',8,53),('upL',4,65),('hangS',6,62),('hangL',19,62),('upS',17,68)):
        if not {(x,yy(y)),(x,yy(y)+(1 if k.endswith('L') else 0))}&(R.solid|R.logs):R.put(k,x,yy(y))
    for k,x,y in(('cactR',10.5,29),('ball',9,30),('ball',16,29),('ball',16,30),('ball',10.5,42),('ball',15,41),('ball',15,42),('ball',8,56),('ball',8,57),('cactR',11.4,55),('ball',14,56)):R.px(G[k],x*16,yy(y)*16)
    R.put('skull',12.2,yy(58));R.put('hook',16,yy(58));R.put('ribs',9,yy(58));R.put('chip',7,yy(58));R.put('bigC',11.5,yy(73)-1) if 0 else None
    R.solid|=W((0,0,25,1));a=area(R,'BadlandsCave','Sub3',env=6,vp=5,**KW)
    a.mapobj(1001,12,yy(71),Direction=1,Length=2,UseAsExitIndex=1,Color=1);a.mapobj(1001,12,yy(-3),Direction=4,Length=3,PipeType=4,StageName='Sub4',ExitIndex=1,Color=1);O(a,6018,12.5,yy(1))
    a.item(2001,*[(x,yy(y)) for x,y in((7,-1),(8,-1),(17,-1),(18,-1),(8,6),(9,6),(16,6),(17,6),(6,10),(7,10),(18,10),(19,10),(12,12),(13,12),(6,18),(7,18),(18,18),(19,18),(6,22),(7,22),(3,31),(4,31),(21,31),(22,31),(9,47),(10,47),(15,47),(16,47),(3,53),(2,54),(22,53),(23,54),(3,59),(2,60),(22,59),(23,60),(5,65),(6,65),(19,65),(20,65),(9,67),(10,67),(15,67),(16,67))])
    a.item(CLOCK,(9,yy(54)),(16,yy(54)),(3,yy(16)));a.item(2038,(18,yy(21)));a.tile(1,(0,yy(-1)),(25,yy(-1)));a.tile(2,(1,yy(-1)),(24,yy(-1)));a.item(2002,(1,yy(-1)));a.item(2033,(24,yy(-1)))
    for x,y,g,n,s in((14.1,22.1,0,6,0),(7,16.5,90,6,0),(10.5,38.3,90,6,0),(13,53.1,45,7,0),(6.5,55.4,20,5,2),(19.5,55.4,250,5,-2)):a.enemy(3006,x*16,yy(y)*16+8,Length=n,Speed=float(s),InitialAngle=float(g))
    for x,y in((9.5,31),(16.5,31),(12.5,18),(10.5,43),(9.5,57),(16.5,57)):a.enemy(3025,x*16,yy(y)*16)
    return a
def desert3():
    R=Room(82);R.palm('crownS',9,8,12);R.palm('crownY',15.5,7,13);R.palm('crownG',28.5,1,12)
    R.fill((22,0,25,6),(40,0,43,6),(31,4,34,14),(63,0,66,9),(71,0,74,9));R.ground((7,13,29,14),(7,12,14,12),(22,12,29,12),(36,13,58,14),(36,12,43,12),(51,12,58,12));R.lay();R.found('mB_5',skip=('sb1','sb2'))
    R.blocks([('b6c',-1,9),('b4',-1,5),('b2',0,3),('b2',0,1),('b2',0,-1),('b2',10,0),('b4',12,-1),('b2',16,2),('b6c',16,-4),('b4',18,2),('b2',21,6),('b2',25,6),('b2',23,7),('b2',30,3),('b2',34,3),('b2',32,2),('b2',39,6),('b2',43,6),('b2',41,7),('b4',44,2),('b2',48,2),('b6c',44,-4),('b4',50,-1),('b2',54,0),('b2',59,0),('b2',61,0),('b4',59,2),('b2',61,6),('b2',61,8),('b4',67,0),('b2',67,4),('b2',69,4),('b4',67,6),('b2',75,0),('b2',77,0),('b4',75,2),('b2',75,6),('b2',75,8),('b6c',79,1),('b2',80,7),('b4',81,9),('b2',81,13),('b4',59,13),('b4',67,13),('b4',75,13)]);R.solid-=R.sand
    R.solid|=W((81,0,81,14));R.lava=W((63,14,66,14),(71,14,74,14));R.logs={(29,3),(36,3),(27,6),(38,6),(30,12),(35,12)}|W((63,13,66,13),(71,13,74,13))
    a=area(R,'Badlands','Sub4',**KW);bones(a,sandbones('mB_5'))
    a.item(2001,*[(x,y) for x,y in((17,11),(18,11),(19,11),(46,11),(47,11),(48,11),(27,4),(28,3),(28,5),(29,7),(32,0),(33,0),(36,7),(37,5),(37,3),(38,4),(52,8),(54,7),(55,6),(56,4),(60,11),(61,11),(68,11),(69,11),(76,11),(77,11))]);a.item(2037,(15,5));a.item(2038,(57,1))
    n='Giant Blaster Head';a.kind(n,[big(tile(119))],HitBoxWidth=30,HitBoxHeight=31,Behavior=FLY,FlyStyle=7,FlyAngle=90,FlyDistance=34,FlySpeed=period(34,300),CanPlayerStandOn=True,CanHurtPlayer=False,WeaponInterval=5,WeaponChance=100,MVR_Shot='Big Bullet',**NOHIT)
    a.kind('Big Bullet',[big(BUL)],Behavior=FLY,FlyStyle=1,FlyAngle=180,FlySpeed=1.5,HitBoxWidth=26,HitBoxHeight=24,OnStomp=0,CanBeEaten=False)
    for x in(31,35):a.enemy(n,x*16,178)
    a.mapobj(1001,5,13,Direction=1,Length=2,UseAsExitIndex=1,Color=3);a.mapobj(1001,79,13,Direction=1,Length=2,PipeType=4,StageName='Sub1',ExitIndex=3,Color=3);return a
def art():
    """what needs the video's frames or the style's sheets"""
    global FACES,FLAME,CAN,BUL,SIGN,ARROW,DARK
    FACES=cut_faces();FLAME=flames();CAN=cannon();j=json.load(open(SM+'Sprite/Enemy.sprite',encoding='utf-8-sig'));I=Image.open(SM+'Sprite/EnemyOverworld.png').convert('RGBA')
    def en(i):a=list(map(int,j['Frames'][i]['Rect'].split()));return np.asarray(I.crop((a[0],a[1],a[2]+1,a[3]+1)))
    BUL=en(BULLET);p=raw('mA_1',133,62,50,50).astype(int);m=(p.max(2)-p.min(2)<45)&((p.max(2)<70)|(p.min(2)>120)&(p[...,2]>p[...,0]-14))|(p[...,0]>150)&(p[...,1]<110)&(p[...,2]>70)|(p.min(2)>95)&(p[...,2]>p[...,0])
    from scipy import ndimage as nd
    m=nd.binary_fill_holes(m);l,n=nd.label(m);s=nd.sum(m,l,range(1,n+1));m=l==1+np.argmax(s);SIGN=lum(rgba(p.astype(np.uint8),m));p=raw('mA_2',124,58,26,22).astype(int);m=(p[...,0]>190)&(p[...,2]>70)&(p[...,1]<120)|(p.min(2)>190);m=nd.binary_fill_holes(m);l,n=nd.label(m);s=nd.sum(m,l,range(1,n+1));m=nd.binary_fill_holes(l==1+np.argmax(s));p[10:15,10:15]=np.where((p[10:15,10:15,:1]>200)&(p[10:15,10:15,1:2]<120),p[10:15,10:15],(255,0,115));ARROW=lum(rgba(p.astype(np.uint8),m))
    d=G['lump'].copy();d[...,:3]=(d[...,:3]*.45).astype(np.uint8);DARK=d
BULLET=0
PIPES={(248,216,32):(247,193,133),(136,88,24):(247,74,31),(216,160,56):(247,133,84),(255,0,128):(248,0,0),(140,15,15):(137,0,0),(184,0,80):(184,0,0)}   # colour 1 orange (caves), 3 red (desert)
KW=dict()
def backdrop():
    """sky, clouds and hills (bbback.py; they scroll at 0.35 of the ground), then the flat olive land"""
    o=np.zeros((240,512,3),np.float32);o[:176]=np.load(Y+'back.npy');o[176:]=(107,92,0);o[176:186]=np.tile(raw('mB_5',1072-5,176,16,10).astype(np.float32),(1,32,1));return np.dstack([o,np.full(o.shape[:2],255.)])
def packs():
    """the two themes for the editor: Badlands (desert) and Badlands Cave (in front of the brick wall), with this stage's sand, logs and pipes"""
    import pack
    r=random.Random(5);R=Room(180,32)
    for x in range(0,176,6):
        for k in range(3):a,b=r.randrange(0,5),r.randrange(1,24);R.ground((x+a,b,x+a+r.choice((0,1,2,4,5)),b+r.choice((0,1,2,5))))
    R.lay();g=Area(R.P[...,:3].astype(np.float32),R.solid,theme='Badlands',name='pack',dy=0,vpages=2);g.scenery(alpha=(R.P[...,3]>0).astype(np.float32))
    f=lambda n:np.dstack([G[n][...,:3].astype(np.float32),np.full((16,16),255.)]);pipe=np.asarray(Image.open(OUT+'SMW/Sprite/PipeBadlandsStage.png'))
    w=G['wall'][...,:3].astype(np.float32);w=np.tile(w,(256//w.shape[0]+1,512//w.shape[1],1))[:256,:512]*.8;wall=np.dstack([w,np.full(w.shape[:2],255.)]);log=G['log'].astype(np.float32);e={82:f('sand'),98:f('sand'),64:log}
    for n,sh,bg,l in(('Badlands','Badlands',(226,221,184),pack.far('Badlands','Badlands',0.,.35)),('BadlandsCave','Badlands Cave',(36,22,20),dict(Name='BadlandsCave',AutoScrollH=0.,AutoScrollV=0.,FixedTo=1,ScrollRatio=1.,ScrollRatioY=1.,UseSameScrollRatioForXY=False,pic=wall))):
        pack.make(n,[g],sh,[l],bg,platform=[log,log,log],extra=e,order=43)
        for B in(OUT+'SMW/',SM):Image.fromarray(pipe).save(B+f'Sprite/Pipe{n}.png')
if __name__=='__main__':
    BULLET=int(os.environ.get('BUL','85'));art();T={64:G['log'],82:G['sand'],98:G['sand']}
    for i in T:T[i]=T[i].astype(np.float32)
    theme('Badlands',(226,221,184),layer=backdrop(),ratio=.35,tiles=T,pipes=PIPES);theme('BadlandsCave',(36,22,20),tiles=T,pipes=PIPES);L=[]
    for f in(desert1,caves,desert2,tower,desert3):L.append(f());print(f.__name__,L[-1].w,L[-1].h)
    write('Boney Badlands (recreation)',"TheLBcats (recreated from the author's own video)",L,[(2*16+8,9*16),(3*16,5*16),(6*16,9*16),(13*16,76*16),(6*16,13*16)],time=800)
    packs()
