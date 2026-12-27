"""Malicious Mangrove, from the author's own HD video. Ground, back rock and decorations are the author's own tiles (his PixelArt Room
shows the whole sheet), put back tile by tile where the video has them; the dark and the light come from the game."""
import sys;sys.path[:0]=['C:/mvr_video/work/kit','C:/mvr_video/yt/lb','C:/mvr_video/yt/lb/mm']
from kb import *
import pickle,os
Y='C:/mvr_video/yt/lb/';os.chdir(Y);from fit import GR,pick;import pixel
pixel.clean=lambda A,**k:(A,A.shape[0]*A.shape[1]//256)                     # the pieces are clean already
G=pickle.load(open(Y+'mm/pieces.pkl','rb'));FIT=pickle.load(open(Y+'mm/fit.pkl','rb'));SHEET=np.load(Y+'mm/sheet.npy').astype(np.float32);BG=np.load(Y+'mm/bgq.npy');W=rects
class Pic:
    def __init__(s,w,h):s.a=np.zeros((h*16,w*16,3),np.float32);s.m=np.zeros((h*16,w*16),np.float32)
    def put(s,p,x,y):
        x,y=int(x),int(y);H,B=s.m.shape;y0,x0=max(0,-y),max(0,-x);p=p[y0:H-y,x0:B-x];y+=y0;x+=x0;h,w=p.shape[:2]
        if h<1 or w<1:return
        k=p[...,3]>127;s.a[y:y+h,x:x+w][k]=p[...,:3][k];s.m[y:y+h,x:x+w][k]=1
def turned(n,f):p=np.rot90(G[n],f%4);return p[:,::-1] if f>3 else p
FILL=np.dstack([SHEET[160:176,160:176],np.full((16,16),255.)]);GREY=G['r'][24:40,72:88] if 0 else np.dstack([np.broadcast_to(np.array([67,69,94.]),(16,16,3)),np.full((16,16),255.)])
def layer(P,cells,n,w,h,mid,like=()):
    ok=lambda x,y:(min(max(x,0),w-1),min(max(y,0),h-1)) in cells or (min(max(x,0),w-1),min(max(y,0),h-1)) in like
    for x,y in cells:
        q=pick(lambda dx,dy:ok(x+dx,y+dy));P.put(mid if q is None else G[n][q[1]:q[1]+16,q[0]:q[0]+16],x*16,y*16)
STILL=dict(AbleToFlip=False,CanBeEaten=False,OnStomp=0,OnHitSpinJump=0,OnHitFireBall=3,OnHitIceBall=2,OnHitBoomerang=3,OnHitShell=3,CanHurtPlayer=False)
def canvas(p,w,h,dx=0):
    o=np.zeros((h,w,4),np.float32);x=(w-p.shape[1])//2+dx;o[h-p.shape[0]:,x:x+p.shape[1]]=p;return o
def kinds(a):
    # vines: rolled up at the wall; Mario near -> they roll out to a ledge; Mario away -> they roll up again
    def vine(n):
        p=G[n];o=np.zeros((32,64,4),np.float32);k=p[...,3]>127;ys,xs=np.nonzero(k);p=p[ys.min():ys.max()+1,:];o[31-p.shape[0]:31,64-p.shape[1]:]=p;return o
    V={n:a.art('Vine_'+n,vine(n)) for n in('coil','half','near','open')};no=dict(STILL,Behavior=0,HitBoxWidth=60,HitBoxHeight=4,OnHitObject=3)
    a.kind('CurlyVine',[V['coil']],TransformCondition=3,TransformConditionValue=44.,TransformID='CurlyVineOut1',**no)
    for i,(p,nx) in enumerate((('half','CurlyVineOut2'),('near','CurlyVineOpen'))):a.kind(f'CurlyVineOut{i+1}',[V[p]],TransformCondition=2,TransformConditionValue=5.,TransformID=nx,**no)
    a.kind('CurlyVineOpen',[V['open']],TransformCondition=4,TransformConditionValue=84.,TransformID='CurlyVineIn1',CanPlayerStandOn=True,MVR_Glow=24,**no)
    for i,(p,nx) in enumerate((('near','CurlyVineIn2'),('half','CurlyVine'))):a.kind(f'CurlyVineIn{i+1}',[V[p]],TransformCondition=2,TransformConditionValue=5.,TransformID=nx,**no)
    # wisps: near Mario they hop, shrink and send a star 11 tiles to the right; the orange one's star becomes a blue wisp there
    S=[a.art(f'WispStar{i}',canvas(G[f'star{i}'],16,16)) for i in(0,1,2)];box=dict(STILL,Behavior=0,HitBoxWidth=12,HitBoxHeight=14,OnHitObject=3,OnHitSpinJump=0)
    for c,n,to in(('b','BlueWisp','WispBurst'),('o','OrangeWisp','BlueWisp')):
        f=[a.art(f'{n}_p{i}',canvas(G[c+str(i)],16,24)) for i in range(6)]
        a.kind(n,[f[0],f[1],f[2],f[1]],delay=10,TransformCondition=3,TransformConditionValue=46.,TransformID=n+'Hop',MVR_Glow=30,**box)
        a.kind(n+'Hop',[f[2],f[3]],delay=7,TransformCondition=2,TransformConditionValue=14.,TransformID=n+'Shrink',MVR_Glow=30,**box)
        a.kind(n+'Shrink',[f[4],f[5]],delay=6,TransformCondition=2,TransformConditionValue=12.,TransformID=n+'Star',MVR_Glow=24,**box)
        a.kind(n+'Star',S,delay=4,FlyStyle=2,FlyAngle=180.,FlySpeed=1.5,TransformCondition=2,TransformConditionValue=118.,TransformID=to,MVR_Glow=36,**dict(box,Behavior=3))
    a.kind('WispBurst',[S[2],S[1],S[2],S[0]],delay=4,MVR_Blast=True,MVR_Glow=56,MVR_Life=24,**dict(box,HitBoxWidth=40,HitBoxHeight=44))
    # the bud opens when a star bursts on it
    b=a.art('Bud_shut',canvas(G['bud'],48,32));o=a.art('Bud_open',canvas(G['budopen'],48,32));g=dict(STILL,Behavior=0,HitBoxWidth=28,HitBoxHeight=26,OnHitObject=0)
    a.kind('NightBud',[b],HP=200,TransformCondition=1,TransformConditionValue=100.,TransformID='NightBudOpen',MVR_Glow=40,**g);a.kind('NightBudOpen',[o],MVR_Glow=40,**dict(g,HitBoxHeight=4,OnHitObject=3))
    a.art('Nothing',np.zeros((16,16,4)));a.kind('SleepingWisp',['Nothing'],HP=200,TransformCondition=1,TransformConditionValue=100.,TransformID='RisingWisp',**dict(g,HitBoxHeight=20))
    a.kind('RisingWisp',['BlueWisp_p0','BlueWisp_p1'],delay=8,FlyStyle=1,FlyAngle=90.,FlySpeed=1.,TransformCondition=2,TransformConditionValue=40.,TransformID='BlueWisp',MVR_Glow=30,**dict(box,Behavior=3))
def put(a,blue=(),orange=(),bud=(),vine=()):
    for L,n in((bud,'NightBud'),(vine,'CurlyVine'),(blue,'BlueWisp'),(orange,'OrangeWisp')):
        for x,y in L:
            if n=='CurlyVine':a.enemy(n,x*16+32,(y+1)*16)
            else:a.enemy(n,x*16,y*16)
TRIM=dict(A=W((14,1,17,5),(22,1,27,4),(74,1,76,6),(68,3,75,6),(93,9,93,9)),D=W((40,18,41,18),(40,20,41,20),(48,17,55,18),(66,18,66,22),(74,18,74,18)))
def area(n,w,vp,oy,rock,name,ground=None,swamp=(),deco=None,env=6,**kw):
    """w tiles wide; the map's row 0 is the level's row oy"""
    H=vp*16-1;gr=set(ground if ground is not None else GR[n]);S=FIT[n][2][0];B=FIT[n][2][1]
    gr={(x,y+oy) for x,y in gr};gr|={(x,y) for x,y0 in [q for q in gr if q[1]==oy] for y in range(oy)};gr|={(x,y) for y in range(oy,H) for x in range(B,w) if (B-1,y) in gr}
    rk={(x,y+oy) for x,y in rock-TRIM.get(n,set())};lone={c for c in rk if not any((c[0]+i,c[1]+j) in rk|gr for i,j in((1,0),(-1,0),(0,1),(0,-1)))};rk-=lone
    P=Pic(w,H);layer(P,rk|{c for c in gr if any((c[0]+i,c[1]+j) in rk for i,j in((1,0),(-1,0),(0,1),(0,-1)))},'r',w,H,GREY,gr);glow=[]
    for k,f,x,y,c in (deco if deco is not None else FIT[n][1]):
        p=turned(k,f);P.put(p,x*16,(y+oy)*16)
        if k!='dots':glow.append((x*16+p.shape[1]/2,(y+oy)*16+p.shape[0],{'sw1':24,'sw2':44,'sw3':32}[k]))
    P.m[[slice(None)]] if False else None;layer(P,gr,'g',w,H,FILL)
    a=Area(P.a,gr,theme='Mangrove' if env else 'MangroveLit',name=name,env=env,dy=1,pages=w//16,vpages=vp,**kw);a.scenery(alpha=P.m);kinds(a);a.art('Glow',np.zeros((16,16,4)))
    if env:
        for x,y,r in glow:a.obj(6040,x,y,PixelArtID='Glow',Scale=1,IsFront=False,Brightness=r)
    for x0,x1,y in swamp:
        for x in range(x0,x1+1):
            for r in range(y+oy,H+1):a.tiles[x,r]=82 if r==y+oy else 98
    a.oy=oy;a.P=P;return a
KW=dict(MaxHP=6,InitialHP=3);RED,BLUE=178,183;PIPE=2
def gone(s,*r):return set(s)-W(*r)
def cave():
    a=area('A',112,1,0,FIT['A'][0],None,swamp=[(2,7,14),(18,23,14),(32,43,14),(72,77,14),(100,103,14)],**KW)
    put(a,blue=[(5,11),(42,11)],bud=[(16,11),(53,11)],vine=[(4,7),(4,13),(20,13),(32,10),(40,11),(56,7),(74,9),(74,12),(100,7),(100,11)])
    a.tile(RED,(14,7),(15,6),(16,5),(17,4));a.tile(BLUE,*W((60,1,60,6)));a.item(2001,(5,6),(6,6),(27,11),(28,11),(101,6),(102,6));a.item(2028,(16,2),(99,3));a.item(2024,(75,11))
    a.tile(1,(20,10),(32,7),(72,9),(73,9),(98,5),(99,5));a.tile(2,(21,10),(33,7));a.tile(152,(34,7),(35,7));a.item(2002,(33,7))
    for x,y,n in((26,3,4),(56,1,2),(74,3,4),(92,5,6)):a.mapobj(1001,x,y,Direction=4,Length=n,Color=PIPE);a.enemy(3026,x*16+16,(y+1)*16+24,Direction=2)
    a.mapobj(1001,90,12,Direction=1,Length=3,Color=PIPE);a.enemy(3026,91*16,12*16);a.enemy(3033,28*16,10*16)
    a.obj(6022,15*16,5*16+8,SignDirection=1);a.obj(6021,93*16+8,13*16);a.mapobj(1001,108,3,Direction=2,Length=2,PipeType=4,StageName='Sub1',ExitIndex=1,Color=PIPE);a.mapobj(1003,0,10);return a
def halls():
    a=area('B',80,1,0,FIT['B'][0],'Sub1',swamp=[(10,17,14),(22,25,14),(36,39,14),(48,69,14)],**KW)
    put(a,orange=[(9,5),(50,7)],bud=[(31,5),(72,7)],vine=[(14,7),(14,11),(22,13),(36,4),(36,9),(48,10),(55,7),(60,13),(64,4),(66,10)])
    a.tile(RED,*W((35,9,35,12)));a.tile(BLUE,(44,4),(45,4));a.item(2001,(15,6),(16,6),(15,10),(16,10),(37,8),(38,8),(49,9),(50,9),(65,3),(66,3),(61,12),(62,12));a.item(2039,(37,3));a.item(2024,(68,12));a.item(2047,(28,4));a.item(2028,(30,11))
    a.mapobj(1001,2,8,Direction=4,Length=6,UseAsExitIndex=1,Color=PIPE);a.mapobj(1001,44,3,Direction=4,Length=3,PipeType=4,StageName='Sub2',ExitIndex=1,Color=PIPE)
    a.obj(6018,7*16+8,13*16);a.obj(6025,42*16+16,7*16,Direction=0);a.obj(6025,42*16+16,9*16,Direction=0);a.enemy(3033,34*16,8*16)
    a.obj(6022,24*16,5*16,SignDirection=2);a.obj(6022,34*16,11*16+8,SignDirection=0);a.obj(6022,45*16,7*16,SignDirection=6);return a
def small():
    gr=set(GR['C'])|W((26,0,31,14));a=area('C',32,1,0,FIT['C'][0],'Sub2',ground=gr,**KW)
    put(a,blue=[(3,11)],bud=[(14,11)],vine=[(20,6)]);a.tile(BLUE,*W((17,7,17,10)));a.item(2028,(20,9));a.item(2003,(23,12))
    a.mapobj(1001,2,12,Direction=1,Length=3,UseAsExitIndex=1,Color=PIPE);a.mapobj(1001,6,12,Direction=1,Length=3,PipeType=4,StageName='Sub3',ExitIndex=1);a.mapobj(1001,21,1,Direction=4,Length=2,PipeType=4,StageName='Sub3',ExitIndex=2,Color=PIPE)
    a.obj(6018,20*16+8,13*16);a.obj(6022,7*16,11*16,SignDirection=2);return a
def deep():
    a=area('D',96,2,2,FIT['D'][0],'Sub3',swamp=[(14,19,14),(30,33,24),(38,41,24),(44,57,28),(74,77,28),(80,87,28)],AutoScroll=13,AutoScrollXSpeed=.5,AutoScrollYSpeed=.16,**KW);o=2
    put(a,blue=[(12,5+o),(68,25+o)],orange=[(32,15+o),(40,23+o)],bud=[(23,5+o),(54,15+o),(62,23+o),(79,25+o),(90,23+o)],vine=[(6,7+o),(16,5+o),(16,13+o),(30,17+o),(30,21+o),(38,19+o),(38,23+o)])
    a.enemy('SleepingWisp',79*16,(25+o)*16)
    a.tile(RED,*W((24,9+o,24,12+o),(46,25+o,49,25+o),(52,25+o,55,25+o),(65,19+o,65,22+o),(82,17+o,82,24+o)));a.tile(BLUE,*W((44,17+o,51,17+o),(58,19+o,58,22+o),(75,17+o,75,24+o)))
    a.item(2001,(17,4+o),(18,4+o),(17,12+o),(18,12+o),(31,16+o),(32,16+o),(39,18+o),(40,18+o));a.item(2024,(32,19+o));a.item(2028,(43,15+o),(72,25+o))
    a.mapobj(1001,2,6+o,Direction=4,Length=9,UseAsExitIndex=1);a.mapobj(1001,6,2+o,Direction=4,Length=5,UseAsExitIndex=2,Color=PIPE);a.mapobj(1001,92,18+o,Direction=4,Length=4,PipeType=4,StageName='Sub4',ExitIndex=1,Color=PIPE)
    a.obj(6022,23*16,(11+o)*16+8,SignDirection=0);a.obj(6022,46*16,(17+o)*16-4,SignDirection=2);a.obj(6022,57*16,(21+o)*16+8,SignDirection=0);return a
def end():
    """the goal and, behind the locked door, the author's PixelArt Room"""
    w=80;X=48;E=gone(FIT['E'][0],(0,0,9,14),(10,0,20,8),(21,0,23,10),(14,0,18,12))|W((10,10,13,12),(19,11,25,12),(24,0,25,4),(25,5,25,7),(14,13,14,13),(19,13,19,13))
    Q=gone(FIT['R'][0],(4,0,21,12))|W((18,0,25,0),(23,1,25,3));gr=GR['E']|W((26,0,47,14))|{(x+X,y) for x,y in GR['R']}|W((74,0,79,14))
    FIT['Z']=(None,[('sw1',0,2,12,1),('sw1',0,X+2,12,1),('sw2',0,X+23,11,1),('sw3',0,X+5,12,1)],(15,80));a=area('Z',w,1,0,E|{(x+X,y) for x,y in Q},'Sub4',ground=gr,swamp=[(14,19,14)],env=0,**KW)
    b=SHEET[64:176,80:336];g=np.roll(BG,-208,1)[64:176,80:336];m=(np.abs(b-g).sum(2)>26);from scipy import ndimage as nd
    lb,k=nd.label(m,np.ones((3,3)));sz=nd.sum(m,lb,range(1,k+1));m=np.isin(lb,1+np.nonzero(sz>20)[0]);a.art('TileSheet',np.dstack([b,m*255.]));a.obj(6040,X*16+80+128,176,PixelArtID='TileSheet',Scale=1,IsFront=False)
    put(a,blue=[(1,13)],bud=[(12,13)]);a.tile(BLUE,(15,11),(16,11),(17,7),(18,7));a.mapobj(1001,4,12,Direction=1,Length=3,UseAsExitIndex=1,Color=PIPE)
    a.obj(6023,8*16,13*16,PairIndex=1,Locked=True,StageName='');a.obj(6023,(X+13)*16,13*16,PairIndex=1,StageName='');a.mapobj(1011,26,8)
    a.item(2037,(X+3,12),(X+6,12),(X+9,12));a.item(2038,(X+16,12),(X+19,12),(X+22,12));a.obj(6009,8*16,10*16+8,Text='PixelArt\nRoom',Scale=1.0);a.obj(6009,(X+13)*16,3*16,Text='You found the PixelArt Room!',Scale=1.0);a.obj(6029,22*16,13*16);return a
if __name__=='__main__':
    lay=np.concatenate([BG[:224],np.broadcast_to(np.median(BG[205:222,60:120].reshape(-1,3),0),(32,512,3))]);lay=np.dstack([lay,np.full(lay.shape[:2],255.)])
    for n in('Mangrove','MangroveLit'):theme(n,(6,10,23),layer=lay,GradationLightInDarkStage=True)
    L=[]
    for f in(cave,halls,small,deep,end):L.append(f());print(f.__name__,L[-1].w,L[-1].h)
    write('Malicious Mangrove (recreation)',"TheLBcats (recreated from the author's own video)",L,[(16,11*16),(3*16,10*16),(3*16,12*16),(3*16,10*16),(5*16,12*16)])
