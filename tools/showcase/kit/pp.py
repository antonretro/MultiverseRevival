"""Peppermint Peak, from the author's own HD video: ground, back rock, candy canes, ornaments and Santa goombas are the author's own pieces
(the bonus room shows the whole sheet), put back tile by tile where the video has them."""
import sys;sys.path[:0]=['C:/mvr_video/work/kit','C:/mvr_video/yt/lb','C:/mvr_video/yt/lb/pp']
from kb import *
import pickle,os,random
Y='C:/mvr_video/yt/lb/';os.chdir(Y)
from cells import GR,RK,FRONT,SIZE
from scipy import ndimage as nd
pixel.clean=lambda A,**k:(A,A.shape[0]*A.shape[1]//256)                     # the pieces are clean already
G=pickle.load(open(Y+'pp/pieces.pkl','rb'));ED=np.load(Y+'pp/mE.npz')['m'].astype(np.float32);W=rects;N=16
class Pic:
    def __init__(s,w,h):s.a=np.zeros((h*16,w*16,3),np.float32);s.m=np.zeros((h*16,w*16),np.float32)
    def put(s,p,x,y):
        x,y=int(x),int(y);H,B=s.m.shape;y0,x0=max(0,-y),max(0,-x);p=p[y0:H-y,x0:B-x];y+=y0;x+=x0;h,w=p.shape[:2]
        if h<1 or w<1:return
        k=p[...,3]>127;s.a[y:y+h,x:x+w][k]=p[...,:3][k];s.m[y:y+h,x:x+w][k]=1
def side(p,d):
    """a ledge's end piece: what is left of the picture behind it, outside the black line, goes"""
    q=p if d>0 else p[:,::-1]
    for y in range(3,16):
        k=[x for x in range(8) if q[y,x,:3].max()<48]
        if k:q[y,:k[0],3]=0

def cell(p,x,y):return p[y*16%32:y*16%32+16,x*16%32:x*16%32+16]
def pick(n):
    u,d,l,r=n(0,-1),n(0,1),n(-1,0),n(1,0)
    if not u and not l:return 0,0
    if not u and not r:return 16,0
    if not d and not l:return 0,16
    if not d and not r:return 16,16
    if not u:return 32,0
    if not d:return 48,16
    if not r:return 48,0
    if not l:return 32,16
    for dx,dy,p in((-1,-1,(64,0)),(1,-1,(80,0)),(-1,1,(64,16)),(1,1,(80,16))):
        if not n(dx,dy):return p
def sheets():
    """dotted back rock: its 96x32 block from the snowy ledge, the rock's end and the rock with a hole; the striped rock has a thin straight edge"""
    e,s,R=G['rockend'].copy(),G['semi'],G['rock'].copy();blk=e[...,:3].sum(2)<60
    for x in range(48):
        q=np.nonzero(blk[16:,x])[0]
        if len(q):e[16+q[-1]+1:,x,3]=0
    f1=G['f1'][...,:3];hole=np.hypot(*(np.mgrid[:32,:32]-15.5))<6.6;lum=f1.sum(2)
    for y,x in zip(*np.nonzero(hole)):k=np.abs(lum-lum[y,x])<5;k&=~hole;R[y,x,:3]=np.median(G['rock'][k][:,:3],0) if k.any() else np.median(G['rock'][~hole][:,:3],0)
    B=np.zeros((32,96,4),np.float32);BL,BM,BR=e[16:,:16],e[16:,16:32],e[16:,32:];B[:16,0:16]=BL[::-1];B[:16,16:32]=BR[::-1];B[16:,0:16]=BL;B[16:,16:32]=BR;B[:16,32:48]=e[:16,16:32];B[16:,48:64]=BM;B[:16,48:64]=s[16:,32:];B[16:,32:48]=s[16:,:16]
    h=G['rock'].copy();h[np.hypot(*(np.mgrid[:32,:32]-15.5))<4.7,3]=0;q=[h[:16,:16],h[:16,16:],h[16:,:16],h[16:,16:]];B[:16,64:80]=q[3];B[:16,80:96]=q[2];B[16:,64:80]=q[1];B[16:,80:96]=q[0];return B,R
ROCK,RFILL=sheets()
def paint(P,cells,w,h,like,kind):
    ok=lambda x,y:(min(max(x,0),w-1),min(max(y,0),h-1)) in cells or (min(max(x,0),w-1),min(max(y,0),h-1)) in like
    for x,y in sorted(cells):
        n=lambda dx,dy:ok(x+dx,y+dy);q=pick(n)
        if kind=='rock':P.put(cell(RFILL,x,y) if q is None else ROCK[q[1]:q[1]+16,q[0]:q[0]+16],x*16,y*16);continue
        if kind=='stripes':
            p=cell(G['f3'],x,y).copy();L=(88,88,130.);K=(8,6,20.)
            for dx,dy,a,b in((0,-1,np.s_[0],np.s_[1:3]),(0,1,np.s_[15],np.s_[13:15]),(-1,0,np.s_[:,0],np.s_[:,1:3]),(1,0,np.s_[:,15],np.s_[:,13:15])):
                if not n(dx,dy):p[b][...,:3]=L
            for dx,dy,a in((0,-1,np.s_[0]),(0,1,np.s_[15]),(-1,0,np.s_[:,0]),(1,0,np.s_[:,15])):
                if not n(dx,dy):p[a][...,:3]=K
            P.put(p,x*16,y*16);continue
        P.put(cell(G['f'+kind],x,y),x*16,y*16)
        if q is not None:p=G['g'+kind][q[1]:q[1]+16,q[0]:q[0]+16];P.put(p,x*16,y*16)
def ledge(P,cells):
    xs=[c[0] for c in cells];ys=[c[1] for c in cells];s=G['semi']
    for x,y in cells:
        i=0 if x==min(xs) else 32 if x==max(xs) else 16;P.put(s[0 if y==min(ys) else 16:16 if y==min(ys) else 32,i:i+16],x*16,y*16)
        if i==16 and y>min(ys):P.put(cell(RFILL,x,y),x*16,y*16)
def cane(P,x,y0,y1,top=True,end=True):
    """a pole round x (tiles), rows y0..y1; top / end: with its round ends"""
    c=G['cane']
    for y in range(y0,y1+1):i=0 if y==y0 and top else 32 if y==y1 and end else 16;P.put(c[:,i:i+16],x*16-8,y*16)
def cutE(x,y,w,h,keep=None):
    """something out of the bright room, without the hills behind it"""
    from clean import isbg
    q=ED[y-3:y+h+3,x-3:x+w+3];b=isbg(q,17);lb,k=nd.label(b);z=nd.sum(b,lb,range(1,k+1));m=~np.isin(lb,1+np.nonzero(z>7)[0]);o=nd.binary_opening(m,np.ones((2,2)));lb,k=nd.label(o,np.ones((3,3)));z=nd.sum(o,lb,range(1,k+1));m=nd.binary_dilation(lb==1+int(np.argmax(z)))&m
    m=nd.binary_fill_holes(m);return np.dstack([q,m*255.])[3:-3,3:-3]
def arrow(n,x,y):
    """the pink arrow the author drew there"""
    z=np.load(Y+f'pp/m{n}.npz')['hi'].astype(np.float32);oy=2 if n=='A' else 0;cx,cy=int(x*16),int(y*16)+oy;q=z[cy-14:cy+14,cx-14:cx+14];pk=(q[...,0]>150)&(q[...,1]<q[...,0]*.62)&(q[...,2]>70);lb,k=nd.label(nd.binary_dilation(pk,np.ones((3,3))));s=nd.sum(pk,lb,range(1,k+1));m=lb==1+int(np.argmax(s))
    o=np.zeros((28,28,4),np.float32);o[m]=(255,255,255,255);o[m&pk]=(255,30,130,255);return o
ARROWY=8
STILL=dict(AbleToFlip=False,CanBeEaten=False,OnStomp=0,OnHitSpinJump=0,OnHitFireBall=3,OnHitIceBall=2,OnHitBoomerang=3,OnHitShell=3,CanHurtPlayer=False)
def ball(c,s=208):
    p=np.zeros((s+32,32,4),np.float32);p[s-16:s]=G['hook'];p[:s-10,15:17]=(8,6,20,255);p[s:]=G[c];return p
def kinds(a):
    """the ornaments sway on their strings: red ones faster than green ones; only a spin jump bounces off them"""
    b=dict(AbleToFlip=False,CanBeEaten=False,HP=100000,OnStomp=1,OnHitSpinJump=4,OnHitFireBall=3,OnHitIceBall=2,OnHitBoomerang=3,OnHitShell=3,OnHitObject=3,CanHurtPlayer=True,Behavior=3,HitBoxWidth=24,HitBoxHeight=28,FlyStyle=7,FlyDistance=32.)
    for c,n,h,v in(('green','GreenOrnament',.49,.35),('red','RedOrnament',.69,.55)):
        t=a.art(n,ball(c));a.kind(n+'Side',[t],FlyAngle=180.,FlySpeed=h,**b);a.kind(n+'Up',[t],FlyAngle=270.,FlySpeed=v,**b)
    a.kind('JollyGoomba',[canvas(G['goomba1'],24,24),canvas(G['goomba2'],24,24)],delay=9,HitBoxWidth=14,HitBoxHeight=16,WalkStyle=1,WalkSpeed=.5,OnStomp=3,OnHitSpinJump=5,CanHurtPlayer=True)
    f=G['flakes'];w=(246,246,255)
    for i in range(4):
        p=f[i//2*16:i//2*16+16,i%2*16:i%2*16+16].copy();p[...,:3]=w
        for k,s in((1,''),(2,'Big')):
            if k==2 and i%2:continue
            a.kind(f'Snowflake{i}{s}',[np.kron(p,np.ones((k,k,1)))],Behavior=3,HitBoxWidth=8,HitBoxHeight=8,FlyStyle=7,FlyAngle=300.-i*20,FlyDistance=70.+i*14,FlySpeed=.35+.08*i,OnHitObject=3,MVR_Glow=26*k,**STILL)
def canvas(p,w,h):o=np.zeros((h,w,4),np.float32);x=(w-p.shape[1])//2;o[h-p.shape[0]:,x:x+p.shape[1]]=p;return o
def area(n,w,vp,oy,name,kind,theme_,env=6,ground=None,poles=(),decor=(),arrows=(),flakes=(),fade=False,extra=None,**kw):
    """map row 0 is the level's row oy"""
    H=vp*16-1;S=lambda c:{(x,y+oy) for x,y in c if y+oy<H};gr=S(ground if ground is not None else GR[n]);last=SIZE[n][1]-1+oy;up=lambda c:c|{(x,y) for x,y0 in [q for q in c if q[1]==oy] for y in range(oy)}|{(x,y) for x,y0 in [q for q in c if q[1]==last] for y in range(last+1,H)}
    gr=up(gr);gr|={(x,y) for x in range(SIZE[n][0],w) for y in range(H) if (SIZE[n][0]-1,y) in gr};rk=up(S(RK.get(n,())))-gr;P=Pic(w,H);touch={c for c in gr if any((c[0]+i,c[1]+j) in rk for i,j in((1,0),(-1,0),(0,1),(0,-1)))}
    paint(P,rk|touch,w,H,gr,'rock' if kind=='1' else 'stripes');semi=set()
    for f in FRONT.get(n,()):f=S(f);ledge(P,up(f) if max(c[1] for c in f)==last else f);t=min(c[1] for c in f);semi|={c for c in f if c[1]==t}
    for x,y0,y1,t,e in poles:cane(P,x,y0+oy,y1+oy,t,e)
    for k,x,y in decor:
        p=dict(small=G['snow'][:,:16],big=G['snow'][:,16:],burr=G['burr'],tree=G['tree']).get(k);p=SPECIAL[k] if p is None else p;P.put(p,x*16,(y+1+oy)*16-p.shape[0])
    paint(P,gr,w,H,(),kind);extra and extra(P)
    if fade:                                                       # deep inside, the author let the ground fade to one colour, in steps
        k=np.zeros((H*16,w*16),bool)
        for x,y in gr:k[y*16:y*16+16,x*16:x*16+16]=True
        d=nd.distance_transform_edt(np.pad(k,16,mode='edge'))[16:-16,16:-16];t=np.clip((d-20)//4*.25,0,1)[...,None]*k[...,None];P.a=P.a*(1-t)+np.array(fade,np.float32)*t
    a=Area(P.a,gr,semi,theme=theme_,name=name,env=env,dy=1,pages=w//16,vpages=vp,**kw);a.scenery(alpha=P.m);kinds(a);a.art('Glow',np.zeros((16,16,4)))
    for x,y,*d in arrows:
        if env:a.obj(6040,x*16,(y+oy)*16+8,PixelArtID='Glow',Scale=1,IsFront=False,Brightness=22)
        t=np.deg2rad(45*(d[0] if d else 0));c,q=np.cos(t),np.sin(t);a.obj(6022,x*16-(c+10*q),(y+oy)*16-(q-10*c),SignDirection=d[0] if d else 0)
    for x,y0,y1,*_ in poles:a.obj(6019,x*16,(y1+oy+1)*16,Length=y1-y0+1)
    for i,x,y,s in flakes:a.enemy(f'Snowflake{i}{s}',x*16,(y+oy)*16)
    a.oy=oy;a.P=P;return a
def orn(a,L):
    """colour, centre x, centre y (map pixels), way"""
    for c,x,y,w in L:n={'g':'Green','r':'Red'}[c]+'Ornament'+{'h':'Side','v':'Up'}[w];a.enemy(n,x-(16 if w=='h' else 0),y+16-(16 if w=='v' else 0)+a.oy*16)
def I(a,t,*c):a.item(t,*[(x,y+a.oy) for x,y in c])
def T(a,t,*c):a.tile(t,*[(x,y+a.oy) for x,y in c])
def pipe(a,x,y,**k):a.mapobj(1001,x,y+a.oy,Color=2,**k)
def plant(a,x,y):a.enemy(3026,x*16+16,(y+1+a.oy)*16+24,Direction=2)              # it hangs under a pipe whose mouth is row y
KW=dict(MaxHP=6,InitialHP=3,MVRKeyCoinsAllAreas=True);TIP='-POINT OF ADVICE-\n'
SPECIAL=dict(sign=cutE(2*16,10*16-8,48,56),bush=cutE(28*16-4,11*16+12,48,20))
def first():
    a=area('A',80,2,10,None,'1','PeppermintCave',poles=[(12,7,10,False,True),(20,9,20,True,False),(36,5,16,True,True),(56,7,16,True,True)],
        decor=[('big',1,16),('small',4,16),('big',8,18),('small',14,18),('burr',15,18),('tree',12,14),('small',25,12),('big',30,12),('tree',44,4),('big',42,6),('small',46,4),('burr',49,4),('small',64,8),('big',69,12),('small',44,14),('big',46,14)],
        arrows=[(12,17.5),(32.1,11.3,7),(67.2,8.3,2)],flakes=[(0,17,6,'Big'),(1,11,12,''),(2,26,5,''),(3,35,12,''),(0,41,1,''),(2,54,3,'Big'),(1,58,10,''),(3,69,5,'')],**KW)
    T(a,64,*W((14,15,17,15),(16,19,17,19),(22,13,23,13),(32,13,33,13),(30,17,33,17),(38,15,39,15),(52,5,55,5),(52,11,53,11),(60,9,61,9),(58,13,61,13)));T(a,1,(44,11),(45,11),(47,11));T(a,2,(46,11),(71,5),(71,9));I(a,2002,(46,11));I(a,2001,(71,5),(71,9))
    I(a,2001,(20,9),(20,10),(27,12),(28,12),(36,5),(36,6),(47,4),(48,4),(56,7),(56,8),(55,11),(55,12));I(a,2024,(31,15));I(a,2028,(55,14))
    pipe(a,14,7,Direction=4,Length=2);plant(a,14,8);pipe(a,60,0,Direction=4,Length=2);plant(a,60,1);pipe(a,66,11,Direction=1,Length=10,PipeType=4,StageName='Sub1',ExitIndex=1)
    a.mapobj(1022,42,11+a.oy,Message=TIP+'You can climb on those yummy candy canes to reach new heights!');a.enemy('JollyGoomba',44*16,(15+a.oy)*16);a.enemy('JollyGoomba',10*16,(19+a.oy)*16);a.obj(6021,6*16,(17+a.oy)*16);return a
def second():
    a=area('B',80,3,0,'Sub1','1','PeppermintCave',ground=GR['B']|W((0,29,1,30)),fade=(66,64,92),
        poles=[(8,35,42,True,False),(12,31,34,False,True),(20,29,36,True,True),(24,19,26,True,True),(32,13,20,True,False),(44,1,8,False,True),(52,1,12,False,True),(60,4,12,True,True)],
        decor=[('burr',7,24),('small',8,24),('big',10,24),('big',3,42),('small',9,42),('burr',11,42),('big',16,20),('small',20,20),('small',16,34),('big',27,20),('small',30,20),('big',39,12),('big',63,12),('burr',67,12),('small',70,12),('big',74,12),('tree',72,4)],
        arrows=[(16,33.5),(24,37.5,6),(20.1,19.4),(36,11.5),(48,4.5),(55.8,8.4),(76.7,8.4,2)],flakes=[(0,5,35,''),(2,15,32,''),(1,22,32,'') ,(3,21,41,''),(0,12,20,'Big'),(1,27,17,''),(2,33,3,''),(0,40,4,'Big'),(3,46,9,''),(1,58,6,''),(2,68,2,''),(0,76,10,'')],**KW)
    T(a,64,(12,21),(13,21),(18,39),(19,39),*W((30,7,33,7)),(42,13),(43,13),(64,5),(65,5),(74,5),(75,5));T(a,2,(67,9),(69,9),(72,9));T(a,1,(70,9));I(a,2001,(67,9),(72,9));I(a,2034,(69,9))
    I(a,2001,(7,39),(7,40),(12,33),(12,34),(19,33),(19,34),(20,30),(20,31),(31,17),(31,18),(44,3),(44,4),(51,3),(51,4),(52,7),(52,8),(60,11),(60,12));I(a,2024,(24,33),(35,5));I(a,2028,(7,23));I(a,2047,(33,20))
    pipe(a,2,29,Direction=4,Length=10,UseAsExitIndex=1);pipe(a,4,31,Direction=4,Length=2);plant(a,4,32);pipe(a,22,13,Direction=4,Length=2);plant(a,22,14);pipe(a,76,11,Direction=1,Length=2,PipeType=4,StageName='Sub2',ExitIndex=1)
    orn(a,[('g',768,128,'h'),('r',896,192,'h')]);[a.enemy('JollyGoomba',x*16+8,(y+1)*16) for x,y in((10,24),(12,42),(38,12),(65,12),(71,12))];a.obj(6018,70*16-4,5*16);return a
def third():
    a=area('C',80,1,0,'Sub2','2','PeppermintIce',poles=[(13,3,10,True,False),(21,7,14,True,True),(29,1,8,True,True),(41,1,8,True,True),(45,5,12,True,True),(53,7,14,True,True),(61,1,8,True,True)],
        decor=[('big',2,8),('small',6,8),('tree',8,8),('burr',11,10),('small',35,6),('big',37,6),('tree',67,4),('burr',72,12),('big',68,12),('small',70,12)],
        arrows=[(17,2.5),(25,9.5,7),(32.5,12.5),(48.7,9.5),(55.7,2.5),(57.7,9.5,4),(64.7,9.5)],flakes=[(0,11,3,''),(2,12,7,'Big'),(1,18,9,''),(3,27,6,''),(0,34,5,''),(2,43,2,''),(1,50,12,''),(0,57,7,'Big'),(3,65,3,''),(2,72,8,'')],**KW)
    I(a,2001,(13,3),(13,4),(12,7),(12,8),(20,7),(20,8),(29,3),(29,4),(32,6),(33,6),(34,12),(35,12),(40,3),(40,4),(41,7),(41,8),(44,7),(44,8),(53,7),(53,8),(60,3),(60,4));I(a,2005,(37,12));I(a,2028,(55,3));I(a,2024,(58,8));I(a,2038,(73,3));T(a,64,*W((71,5,74,5)))
    pipe(a,2,0,Direction=4,Length=5,UseAsExitIndex=1);pipe(a,73,11,Direction=1,Length=4,PipeType=4,StageName='Sub3',ExitIndex=1);a.mapobj(1022,36,3,Message=TIP+'You can spin jump off the Bowser ornaments. The green ones are slower than the red ones!')
    orn(a,[('g',272,96,'h'),('r',272,192,'h'),('g',400,48,'h'),('r',400,96,'h'),('g',400,192,'h'),('g',784,80,'v'),('r',912,112,'v'),('g',912,176,'v'),('r',1040,80,'v')]);return a
def fourth():
    a=area('D',32,3,0,'Sub3','2','PeppermintIce',poles=[(4,4,15,True,True),(8,12,19,False,True),(12,20,23,True,False),(12,28,31,False,True),(16,28,31,False,True),(20,20,31,True,True)],
        decor=[('big',7,7),('burr',11,7),('small',19,7),('big',22,7),('small',14,23),('tree',16,23),('big',5,31),('small',8,31)],arrows=[(21,3.2,2),(23,22.5,6),(23,30.5,6)],flakes=[(0,5,8,''),(2,14,4,''),(1,16,12,''),(0,6,22,'Big'),(3,17,18,''),(2,10,30,''),(1,21,27,''),(3,3,18,'')],**KW)
    I(a,2001,(11,20),(11,21),(11,30),(11,31),(15,30),(15,31),(19,20),(19,21),(20,24),(20,25),(19,28),(19,29));I(a,2024,(16,10))
    pipe(a,2,30,Direction=1,Length=17,UseAsExitIndex=1);pipe(a,20,6,Direction=1,Length=2,PipeType=4,StageName='Sub4',ExitIndex=1)
    a.enemy('JollyGoomba',9*16,32*16);a.enemy('JollyGoomba',16*16+8,24*16)
    orn(a,[('r',128,96,'h'),('r',128,224,'h'),('r',128,352,'h'),('r',128,480,'h'),('g',256,224,'h'),('g',256,352,'h'),('g',192,80,'v'),('g',192,272,'v')]);return a
def last():
    """outdoors: the goal, and the author's bonus room behind the red door"""
    X=48;w=80;gr=W((0,13,7,14))|W((16,13,41,14))|W((42,0,X,14),(X+25,0,w-1,14),(X,13,w-1,14),(X,0,X+25,0));SIZE['Z']=(w,15);GR['Z']=gr
    a=area('Z',w,1,0,'Sub4','1','PeppermintPeak',env=0,poles=[(12,5,14,True,False)],decor=[('small',1,12),('big',5,12),('tree',21,12),('bush',28,12)],flakes=[(0,9,5,''),(1,19,6,''),(2,28,4,'')],extra=lambda P:paint(P,W((0,13,7,15)),w,16,(),'2'),**KW)
    I(a,2001,(12,3),(13,2),(14,2));I(a,2024,(16,2));a.mapobj(1022,6,9,Message=TIP+'Six red coins open the red door. Did you find them all?')
    a.obj(6023,19*16,13*16,PairIndex=1,Locked=True,StageName='');a.obj(6023,(X+22)*16,13*16,PairIndex=1,StageName='');a.obj(6009,283,153,Text='Bonus\n Room!',Scale=1.0);a.obj(6021,3*16+8,13*16);a.obj(6029,24*16+8,13*16);a.mapobj(1011,31,8)
    a.art('Show',show());a.obj(6040,X*16+12*16,11*16+8,PixelArtID='Show',Scale=1,IsFront=False);I(a,2037,(X+3,12),(X+6,12),(X+9,12));I(a,2038,(X+12,12),(X+15,12),(X+18,12));return a
def show():
    """the author's pieces, as his bonus room shows them"""
    o=np.zeros((136,320,4),np.float32);x=y=0
    def put(p,x,y):h,w=p.shape[:2];k=p[...,3]>127;o[y:y+h,x:x+w][k]=p[k]
    put(G['g1'][:,:32],0,0);put(G['g2'][:,:32],0,40);put(G['f1'],40,0);put(G['f2'],40,40);put(G['semi'],80,0);put(G['rockend'],80,40);put(G['f3'],136,40);put(G['tree'],176,0);put(G['snow'],176,56);put(G['cane'],136,8);put(G['burr'],232,56);put(G['flakes'],0,80);put(np.concatenate([G['hook'],G['green']]),216,0);put(np.concatenate([G['hook'],G['red']]),256,0);put(G['goomba1'],256,56);put(G['goomba2'],284,56);return o
def cave_layer(sky,pill,mark):
    """bands of mist in rows of 16 px, and little stars"""
    L=np.zeros((240,512,3),np.float32)+np.array(sky,np.float32);Yy,Xx=np.mgrid[:240,:512]
    for r,x0,x1 in((0,60,150),(0,290,380),(1,-20,40),(1,217,264),(1,476,512),(2,0,72),(2,115,158),(2,228,291),(2,352,382),(2,500,560),(4,-132,46),(4,128,290),(5,130,265),(5,388,423),(5,430,534),(6,10,95),(6,253,315),(7,-34,39),(7,115,182),(7,227,292),(7,385,402),(7,430,457),(9,63,122),(9,302,390),(10,-5,30),(10,100,213),(10,256,323),(10,333,419),(11,148,245),(11,385,486),(12,115,171),(12,365,397),(14,85,171),(14,307,409)):
        for s in(-512,0,512):
            a,b=x0+s,x1+s;cx=np.clip(Xx,a+8,b-9);L[((Xx-cx)**2+((Yy-r*16-7.5)*1.0)**2<66)&(Xx>=a)&(Xx<b)]=pill
    for i,(x,y) in enumerate(((40,60),(97,141),(188,52),(214,196),(281,120),(330,84),(352,205),(414,33),(470,160),(496,96),(150,226),(18,180))):
        for d in(-2,-1,0,1,2):L[y+d,x+d]=mark;L[y+d,x-d]=mark
    return np.dstack([L,np.full((240,512),255.)])
def snow():d=G['dots'][:,:16].copy();d[...,:3]=(214,218,245);d[...,3]=np.where(d[...,3]>127,255,0);return np.tile(d,(15,32,1))
def themes():
    day=np.load(Y+'pp/day.npy').astype(np.float32);day=np.dstack([day,np.full(day.shape[:2],255.)])
    lc,dc=ED[60:76,23*16:24*16],ED[60:76,25*16-5:26*16-5];dot=np.zeros((17,17,4));dot[8,8]=(200,60,60,12);v={i:dot for i in range(46,52)}        # the candy canes are part of the picture; an empty frame would bring the style's vine back
    def post(x,y,h):
        q=ED[y:y+h,x:x+17];k=np.zeros((h,17),bool);return q
    for n,b,l in(('PeppermintCave',(20,38,62),cave_layer((20,38,62),(30,56,78),(96,110,150))),('PeppermintIce',(28,28,68),cave_layer((28,28,68),(54,54,82),(104,104,160))),('PeppermintPeak',(21,46,72),day)):
        theme(n,b,layer=l,ratio=.667 if n!='PeppermintPeak' else .5,over=[('Snow',snow(),1.,-.35,.7)],skin={'MapObject':{**v,**POST}},base={'MapObject':'MapObjectSnow'} if n=='PeppermintPeak' else {},fixed=1 if n=='PeppermintPeak' else 2,GradationLightInDarkStage=True)
def posts():
    """the goal's two poles are candy canes too: light in front, dark behind"""
    o={}
    for x,cap,seg in((368,76,77),(396,78,79)):
        p=np.dstack([ED[57:57+44,x:x+17],np.full((44,17),255.)]);p[:,0,3]=0
        if cap==76:p[:,16,3]=0
        c=p[:9].copy()
        for r,k in enumerate((5,3,2,1,1)):c[r,:k+1,3]=0;c[r,16-k:,3]=0
        o[cap]=c;o[seg]=p[16:33].copy()
    return o
if __name__=='__main__':
    POST=posts();themes();L=[]
    for f in(first,second,third,fourth,last):L.append(f());print(f.__name__,L[-1].w,L[-1].h)
    write('Peppermint Peak (recreation)',"TheLBcats (recreated from the author's own video)",L,[(2*16,26*16),(3*16,41*16),(3*16,8*16),(3*16,29*16),(3*16,12*16)])
    import pack
    c=G['cane'];mid=c[:,16:32];end=c[:,32:48];VINE={}
    for i in(0,1):VINE[46+i]=c[2:16,:16];VINE[48+i]=np.concatenate([mid[-1:],mid]);VINE[50+i]=np.concatenate([end[:14],end[15:]])
    s=G['semi'];led=[s[:16,i:i+16].copy() for i in(0,16,32)];side(led[0],1);side(led[2],-1);dots=dict(Name='PeppermintSnow',AutoScrollH=-.35,AutoScrollV=.7,FixedTo=2,ScrollRatio=1.,ScrollRatioY=1.,UseSameScrollRatioForXY=False,pic=snow())
    def lay(src,q):return dict(pack.far(src,src,0,q),FixedTo=1 if src=='PeppermintPeak' else 2)
    for n,sh,A,bg,q,env in(('PeppermintPeak','Peppermint Peak',L[:1]+L[4:],(21,46,72),.5,0),('PeppermintCave','Peppermint Cave',L[:1]+L[4:],(20,38,62),.667,6),('PeppermintIce','Peppermint Ice Cave',L[2:4],(28,28,68),.667,6)):
        pack.make(n,A,sh,[lay(n,q),dots],bg,env=env,platform=led,skin={'MapObject':{**VINE,**POST}},base={'MapObject':'MapObjectSnow'},GradationLightInDarkStage=True)
