"""Futuristic Frenzy, from the author's own HD video: the dark lab, the silhouettes, the wandering beams and the goal with its bonus room.
Walls are the author's own tiles (his bonus room shows the whole sheet), found cell by cell in the dark; the light comes from the game."""
import sys;sys.path[:0]=['C:/mvr_video/work/kit','C:/mvr_video/yt/fu']
from kb import *
import pickle
Y='C:/mvr_video/yt/fu/';W=rects
import pixel
def quick(A,colours=56,**k):
    C,q=pixel.palette(A[::2,::2] if A.shape[1]>1300 else A,colours);return pixel.snap(A,C,q,6),A.shape[0]*A.shape[1]//256
pixel.clean=quick
SP=pickle.load(open(Y+'spr.pkl','rb'));DET=pickle.load(open(Y+'det.pkl','rb'));LIB=np.load(Y+'lib.npy');G=np.load(Y+'goal.npy').astype(np.float32);S=np.load(Y+'sheet.npy').astype(np.float32)
at=lambda x,y,w=1,h=1:np.s_[y*16:(y+h)*16,x*16:(x+w)*16]
class Pic:
    """a picture with see-through parts, put together from pieces"""
    def __init__(s,w,h):s.a=np.zeros((h*16,w*16,3),np.float32);s.m=np.zeros((h*16,w*16),np.float32)
    def put(s,p,x,y):
        x,y=int(x),int(y);H,B=s.m.shape;y0,x0=max(0,-y),max(0,-x);p=p[y0:H-y,x0:B-x];y+=y0;x+=x0;h,w=p.shape[:2]
        if h<1 or w<1:return
        k=p[...,3]>127 if p.shape[2]==4 else np.ones((h,w),bool);s.a[y:y+h,x:x+w][k]=p[...,:3][k];s.m[y:y+h,x:x+w][k]=1
MIR=lambda p:p[:,::-1]
def fitted(K,solid,w,h):
    f=np.load(Y+f'fit{K}.npz')['i'];return {(x,y):int(f[min(y,f.shape[0]-1),min(x,f.shape[1]-1)]) for x,y in solid if 0<=x<w and 0<=y<h}
def rain(P,cells):
    for x,y in cells:P.put(SP['rain'][:,(x%2)*16:(x%2)*16+16],x*16,y*16)
def plants(P,L):
    for t,f,x,y in L:p=SP[t];p=MIR(p) if f else p;P.put(p,x,y*16-p.shape[0])
def plugs(P,beams):
    for x,y,_ in beams:P.put(MIR(SP['plug']),x*16,y*16);P.put(SP['plug'],x*16+56,y*16)
SAFE=dict(AbleToFlip=False,CanBeEaten=False,OnStomp=1,OnHitSpinJump=1,OnHitFireBall=3,OnHitIceBall=2,OnHitBoomerang=3,OnHitShell=3,OnHitObject=3)
def beamkinds(a):
    a.art('Beam_none',np.zeros((16,64,4)));w=a.art('Beam_warn',SP['warn0'])
    for n,(o,wr,l) in dict(Slow=(132,102,126),Fast=(36,102,62)).items():
        calm=dict(SAFE,Behavior=0,CanHurtPlayer=False,OnStomp=0,OnHitSpinJump=0,HitBoxWidth=2,HitBoxHeight=2,TransformCondition=2)
        a.kind(n+'Off',['Beam_none'],TransformConditionValue=float(o),TransformID=n+'Warn',**calm);a.kind(n+'Warn',[w,w,'Beam_none'],delay=17,TransformConditionValue=float(wr),TransformID=n+'On',**calm)
        a.kind(n+'On',[a.art('Beam_on0',SP['on0']),a.art('Beam_on1',SP['on1'])],delay=5,Behavior=0,HitBoxWidth=56,HitBoxHeight=8,CanHurtPlayer=True,TransformCondition=2,TransformConditionValue=float(l),TransformID=n+'Off',**SAFE)
def beams(a,slow,fast):
    beamkinds(a)
    for L,n in((slow,'Slow'),(fast,'Fast')):
        for x,y,ph in L:a.enemy(n+('On' if ph else 'Off'),x*16+32,y*16+16)
def amps(a,L,glow=0):
    a.kind('Amp',[SP['amp0'],SP['amp1']],delay=5,Behavior=0,HitBoxWidth=20,HitBoxHeight=20,CanHurtPlayer=True,**SAFE)
    for x,y in L:
        a.enemy('Amp',x*16,y*16+13)
        if glow:a.art('Glow',np.zeros((16,16,4)));a.obj(6040,x*16,y*16+8,PixelArtID='Glow',Scale=1,IsFront=False,Brightness=glow)
def doors(a,*L):
    for x,y,n in L:
        for k in range(n):a.obj(6025,x*16+16,(y+2+2*k)*16,Direction=0)
ARROW=[];WHITE=SP['white'][0];KW=dict(MaxHP=6,InitialHP=3,AbilityFlag=0x12b3)
def wallpic(K,solid,w,h,det,lk=None):
    P=Pic(w,h);sol,rn,pl=det;H,B=rn.shape
    R={(x,y) for y in range(h) for x in range(w) if y<H and x<B and rn[y,x] and (x,y) not in solid};nr={(x,y) for y in range(h) for x in range(w)}
    return P,R,[p[1:] for p in pl]
def fixrain(R,obj,solid):
    """behind things that move or shine the rain goes on as above and below them"""
    R=set(R)
    for x,y in obj:
        n=sum((x,y+d) in R for d in(-2,-1,1,2) if (x,y+d) not in obj and (x,y+d) not in solid);t=sum(1 for d in(-2,-1,1,2) if (x,y+d) not in obj and (x,y+d) not in solid);R.discard((x,y))
        if t and n*2>=t:R.add((x,y))
    return R
# ---- A: the dark lab
A_slow=[(10,4,0),(10,9,0),(28,4,1),(28,9,1),(36,4,0),(36,9,0),(50,11,1),(60,11,0),(68,7,1),(100,7,1),(120,8,0),(130,8,1),(148,9,0),(158,5,1)]
A_fast=[(78,9,0),(84,9,1),(90,9,0),(100,8,0),(110,7,1),(110,8,0),(140,9,1),(144,9,0),(162,5,0),(166,5,0),(176,5,1),(176,8,0),(184,5,0),(184,8,1)]
A_solid=W((0,0,43,3),(44,0,187,0),(0,4,9,4),(14,4,27,4),(32,4,35,4),(40,4,43,4),(0,5,1,8),(0,9,9,14),(14,9,17,14),(18,13,23,14),(24,9,27,14),(10,10,13,14),(28,10,31,14),(32,9,35,14),(40,9,43,14),(44,11,49,14),(50,12,53,14),(54,11,59,14),(50,5,53,6),
 (60,5,67,6),(64,7,67,7),(64,11,77,14),(72,7,77,10),(82,0,83,4),(88,0,89,4),(82,9,83,10),(88,9,89,10),(78,10,95,14),(94,7,99,14),(94,9,95,9),(104,7,109,8),(106,9,107,10),(114,0,119,8),(104,13,139,14),(124,7,129,8),(134,0,137,8),(138,5,139,8),(152,0,157,4),(152,9,157,14),(170,5,175,14),(180,5,183,14),(188,0,191,14))
A_white=W((18,9,19,9),(22,9,23,9),(36,14,39,14),(54,5,54,5),(59,5,59,5),(60,14,63,14),(100,14,103,14),(140,14,151,14),(158,10,169,10),(184,6,187,6),(184,9,187,9))
A_q=[(20,9),(75,3),(96,3)];A_brick=[(21,9),(74,3)]+[(x,7) for x in range(120,124)];A_flip=[(x,7) for x in range(130,134)]
A_amp=[(47,6),(57,6),(83,6),(89,6),(107,2),(127,2),(146,6),(164,2),(164,13)]
A_coin=[(11,6),(12,6),(29,6),(30,6),(37,6),(38,6),(51,8),(52,8),(55,3),(56,3),(61,8),(62,8),(79,8),(80,8),(85,8),(86,8),(91,8),(92,8),(101,6),(102,6),(111,6),(112,6),(116,11),(117,11),(136,11),(137,11),(145,13),(146,13),(154,7),(155,7),(163,9),(164,9),(172,3),(173,3),(178,11),(177,12),(178,13),(181,3),(182,3),(185,11),(186,12)]
A_red=[(37,12),(185,13)];A_big={(58,2):2037,(101,11):2038,(139,2):2039}
A_door=[(66,1,2),(106,11,1),(118,9,2),(138,9,2),(156,5,2),(174,1,2)]
def lab():
    w,h=192,15;P,R,pl=wallpic('A',A_solid,w,h,DET['A']);ob=W(*[(x,y,x+3,y) for x,y,_ in A_slow+A_fast])|A_white|set(A_q+A_brick+A_flip+A_coin+A_red)|W(*[(x-1,y-1,x+1,y+1) for x,y in A_big])|W(*[(x-1,y-1,x,y) for x,y in A_amp])|W(*[(x,y,x+1,y+2*n-1) for x,y,n in A_door])|W((126,11,128,12),(4,8,5,8),(20,6,22,8),(98,5,100,6))
    rain(P,fixrain(R,ob,A_solid))
    for (x,y),i in fitted('A',A_solid,w,h).items():P.put(LIB[i],x*16,y*16)
    pl=[p for p in pl if not(p[2]==1168)]+[('tall',0,1376-64,9)][:0];plants(P,pl);plugs(P,A_slow+A_fast)
    a=Area(P.a,A_solid,theme='Futuristic',env=6,dy=1,pages=12,**KW);a.scenery(alpha=P.m);beams(a,A_slow,A_fast);amps(a,A_amp,24)
    a.item(2001,*A_coin);a.item(2024,*A_red);[a.item(t,c) for c,t in A_big.items()];a.tile(64,*A_white);a.tile(2,*A_q);a.tile(1,*A_brick);a.tile(152,*A_flip);a.item(2002,(120,6));a.item(2002,(20,9));a.item(2002,(75,3))
    doors(a,*A_door);a.obj(6018,126*16+8,13*16);a.mapobj(1003,4,8);a.obj(6056,186*16,15*16,Width=4,Height=2,Direction=1,Index=1,TargetIndex=1,StageName='Sub1');return a
# ---- B: the silhouettes
B_slow=[(12,4,0),(12,11,0),(22,6,1),(22,9,1),(57,14,1),(62,14,1),(72,11,1),(77,11,1),(82,11,1)];B_fast=[(52,14,0)]+[(x,8,0) for x in(92,97,102,107,112,122,126,130,134,138,142,146,150)]
B_white=W((2,11,5,11),(22,4,25,4),(32,4,35,4),(38,4,39,4),(92,9,95,9),(97,9,100,9),(102,9,105,9),(107,9,110,9),(112,9,115,9),(122,13,129,13),(134,13,141,13),(146,13,153,13),(162,6,163,6),(174,6,175,6))
B_amp=[(9,6),(49,3),(59,12),(79,6),(94,14),(99,14),(104,14),(109,14),(114,14),(119,3),(132,3),(144,3),(157,3)]
B_coin=[(48,6),(49,6),(68,6),(69,6),(96,6),(106,6),(151,11),(152,11),(180,4),(181,4)];B_red=[(29,2),(125,11)]
B_rail=[(14,8),(34,8),(44,8),(54,8),(59,6),(64,8),(74,8),(79,10),(84,8)]
B_solid=W((0,0,1,14),(6,0,7,4),(10,0,11,4),(8,0,9,0),(8,3,9,4),(6,11,11,14),(16,4,21,14),(26,0,28,9),(31,0,31,9),(29,4,30,9),(22,14,45,14),(46,0,51,1),(46,8,51,14),(56,14,56,14),(61,14,61,14),(66,8,71,14),(76,11,76,14),(81,11,81,14),(76,0,81,4),(86,8,91,14),(96,8,96,14),(101,8,101,14),(106,8,106,14),(111,8,111,14),
 (116,0,121,1),(116,8,121,14),(130,9,133,14),(142,9,145,14),(154,0,159,1),(154,8,159,14),(160,10,165,14),(166,8,171,14),(172,10,177,14),(178,6,183,14),(190,0,191,14))
WINDOW=W((8,1,9,2),(18,6,19,7),(18,10,19,11),(28,6,29,7),(48,10,49,11),(68,10,69,11),(88,10,89,11),(118,10,119,11),(156,10,157,11),(168,10,169,11),(180,8,181,9),(180,12,181,13))
B_plants=[('tall',1,112,11),('sprout',1,160,11),('tall',1,272,4),('sprout',1,320,4),('sprout',1,464,4),('short',1,400,14),('sprout',1,496,14),('short',1,576,14),('sprout',1,600,14),('sprout',1,704,14),('short',1,736,8),('tall',1,816-8,8),('sprout',1,800,8),('short',0,66*16,8),('sprout',1,71*16-6,8),('tall',0,57*16+2,14),('tall',0,87*16,8),('short',1,91*16-8,8),('tall',0,120*16,8)]
def shadow():
    w,h=192,15;z=np.load(Y+'mB.npz')['m'].astype(np.float32).max(2)[:240];P=Pic(w,h);R=DET['B'][1];ob=B_white|W(*[(x,y,x+3,y) for x,y,_ in B_slow+B_fast])|W(*[(x-1,y-1,x,y) for x,y in B_amp])|set(B_coin+B_red)|W(*[(x-1,y,x,y+4) for x,y in B_rail])|W((168,6,170,7))
    R={(x,y) for y in range(15) for x in range(190) if R[y,x] and (x,y) not in B_solid-WINDOW}
    q=SP['rain'].copy();q[...,:3]=(225,255,255)
    for x,y in fixrain(R,ob,B_solid):P.put(q[:,(x%2)*16:(x%2)*16+16],x*16,y*16)
    for x,y in B_solid-WINDOW:
        c=np.zeros((16,16,4),np.float32);c[...,3]=255.
        for dx,dy,u,v in((-1,-1,0,0),(1,-1,15,0),(-1,1,0,15),(1,1,15,15)):           # round corners, as in the video
            if not({(x+dx,y),(x,y+dy)}&B_solid) and 0<y+dy<15:
                for i in range(3):
                    for j in range(3-i):c[v+(j if v==0 else -j),u+(i if u==0 else -i),3]=0
        P.put(c,x*16,y*16)
    k=np.zeros((80,8,4),np.float32)                                                        # the rails of the lifts
    for y in range(0,80):
        k[y,1:7,3]=255 if (y<6 or y>73 or y%4<2) else 0
        if 1<y<5 or 74<y<78:k[y,3:5,3]=0
    for x,y in B_rail:P.put(k,x*16-4,y*16+2)
    plants(P,B_plants);plugs(P,B_slow+B_fast)
    a=Area(P.a,B_solid-WINDOW,theme='FuturisticShadow',name='Sub1',env=4,dy=1,pages=12,**KW);a.scenery(alpha=P.m);beams(a,B_slow,B_fast);amps(a,B_amp)
    a.kind('RailLift',[SP['lift']],Behavior=3,FlyStyle=7,FlyAngle=90.,FlySpeed=.6,FlyDistance=64.,HitBoxWidth=48,HitBoxHeight=14,CanPlayerStandOn=True,CanHurtPlayer=False,**dict(SAFE,OnStomp=0,OnHitSpinJump=0))
    a.kind('RailLiftDown',[SP['lift']],Behavior=3,FlyStyle=7,FlyAngle=270.,FlySpeed=.6,FlyDistance=64.,HitBoxWidth=48,HitBoxHeight=14,CanPlayerStandOn=True,CanHurtPlayer=False,**dict(SAFE,OnStomp=0,OnHitSpinJump=0))
    for n,(x,y) in enumerate(B_rail):a.enemy('RailLift' if n%2==0 else 'RailLiftDown',x*16,y*16+(80 if n%2==0 else 16))
    a.item(2001,*B_coin);a.item(2024,*B_red);a.item(2002,(174,6));a.tile(64,*(B_white-{(174,6),(175,6),(162,6),(163,6)}));a.tile(2,(174,6));a.tile(1,(175,6),(162,6),(163,6));a.obj(6018,168*16+8,8*16)
    a.mapobj(1003,4,2);a.obj(6056,187*16,15*16,Width=6,Height=2,Direction=1,Index=2,TargetIndex=2,StageName='Sub2');return a
# ---- C: the two beams that wander along with the camera
C_solid=W((0,0,124,0),(0,1,5,14),(6,11,20,14),(20,5,25,14),(34,5,39,14),(60,5,65,14),(98,5,103,14),(104,9,124,14),(120,1,124,8),(125,0,127,14))
C_white=W((16,7,19,7),(28,9,31,9),(40,9,43,9),(44,10,44,10),(45,11,45,11),(46,12,46,12),(47,13,47,13),(48,14,51,14),(52,13,52,13),(53,12,53,12),(54,11,54,11),(55,10,55,10),(56,9,59,9),(58,13,59,13),(68,9,71,9),(74,13,77,13),(80,9,83,9),(86,5,89,5),(92,9,95,9))
C_amp=[(50,6),(50,8),(70,2),(76,4),(76,8),(82,2),(88,8),(88,12),(94,2)]
C_coin=[(22,3),(23,3),(29,7),(30,7),(36,3),(37,3),(41,7),(42,7),(46,3),(47,2),(48,2),(49,12),(50,12),(57,7),(58,7),(62,3),(63,3),(69,7),(70,7),(75,11),(76,11),(81,7),(82,7),(87,3),(88,3),(93,7),(94,7),(100,3),(101,3),(107,7),(108,7),(115,7),(116,7)];C_red=[(58,11),(118,7)]
C_door=[(24,1,2),(38,1,2),(64,1,2),(102,1,2)]
def tall(k,face='amp'):
    """the standing beam with an Amp at each end; 26 x 194"""
    o=np.zeros((194,26,4),np.float32);b=np.rot90(SP[f'on{k}'],1);b=np.concatenate([b]*3)[:150]
    def put(p,y,x):
        h,w=p.shape[:2];m=p[...,3]>0;o[y:y+h,x:x+w][m]=p[m]
    put(b,22,5);p=SP[f'{face}{k}'];put(p,0,(26-p.shape[1])//2);put(p,194-p.shape[0],(26-p.shape[1])//2);return o
def wander():
    w,h=128,15;P,R,pl=wallpic('C',C_solid,w,h,DET['C']);ob=C_white|set(C_coin+C_red)|W(*[(x-1,y-1,x,y) for x,y in C_amp])|W(*[(x,y,x+1,y+3) for x,y,_ in C_door])|W((49,1,51,3),(111,3,112,8),(8,9,9,10),(19,9,19,10));rain(P,fixrain(R,ob,C_solid))
    for (x,y),i in fitted('C',C_solid,w,h).items():P.put(LIB[i],x*16,y*16)
    plug=LIB[fitted('C',{(103,12)},w,h)[103,12]]
    for x in range(120,128):
        for y in range(0,15):
            if x>=121:P.put(LIB[fitted('C',{(110+(x%6),13)},w,h)[110+(x%6),13]],x*16,y*16)
    for x in range(0,4):
        for y in range(15):P.put(LIB[fitted('C',{(8+x*2,14)},w,h)[8+x*2,14]],x*16,y*16)
    plants(P,[p for p in pl if p[1:]!=(1,304,10)]+[('short',0,19*16,11)])
    F=np.load(Y+'f.npy',mmap_mode='r');q=np.stack([np.asarray(F[k])[60:96,190:226] for k in range(2012,2028)]).astype(np.float32).max(0);k=q[...,0]>90;ys,xs=np.where(k[3:33]);q=q[ys.min()+3:ys.max()+4,xs.min():xs.max()+1];k=k[ys.min()+3:ys.max()+4,xs.min():xs.max()+1];ARROW.append(np.dstack([q,k*255.]));P.put(ARROW[0],112*16-q.shape[1]//2,3*16-6)
    a=Area(P.a,C_solid,theme='Futuristic',name='Sub2',env=1,dy=1,pages=8,AutoScroll=13,AutoScrollXSpeed=.665,AutoScrollYSpeed=0.,**KW);a.scenery(alpha=P.m);amps(a,C_amp,40)
    a.kind('TallBeam',[tall(0),tall(1)],delay=4,Behavior=3,FlyStyle=1,FlyAngle=180.,FlySpeed=.665,FlyDistance=0.,HitBoxWidth=10,HitBoxHeight=190,CanHurtPlayer=True,TransformCondition=2,TransformConditionValue=2190.,TransformID='SadBeam',**SAFE)
    a.kind('SadBeam',[tall(0,'sad'),tall(1,'sad')],delay=6,Behavior=3,FlyStyle=1,FlyAngle=270.,FlySpeed=2.5,FlyDistance=0.,HitBoxWidth=2,HitBoxHeight=2,CanHurtPlayer=False,**SAFE)
    for x in(31,383):a.enemy('TallBeam',x,221)
    a.item(2001,*C_coin);a.item(2024,*C_red);a.item(2037,(50,2));a.item(2047,(19,10));a.tile(64,*C_white);a.tile(178,(111,6),(112,6));doors(a,*C_door)
    a.mapobj(1001,111,7,Direction=1,Length=2,PipeType=4,StageName='Sub3',ExitIndex=1,Color=2);a.obj(6062,116*16,9*16)
    a.mapobj(1003,9,10);return a
# ---- D: the goal, and the bonus room
def end():
    w=80;P=Pic(w,15);F=np.concatenate([G,np.zeros((0,416,3))]);sol=W((0,11,5,14),(6,13,19,14),(20,9,47,14),(48,13,73,14),(74,0,79,14),(36,0,47,8))
    bg=np.array((5,11,19),np.float32);teal=lambda q:(q[...,2]>q[...,0]*2)&(q[...,1]>q[...,2]*.72)&(q[...,2]>24)
    for x0,Q,x1 in((0,G,26),(48,S,26)):
        q=Q[:240,:416];m=np.zeros(q.shape[:2],bool)
        for x in range(26):
            for y in range(15):
                c=at(x,y)
                if (x0+x,y) in sol:m[c]=1
        P.put(np.dstack([q,m*255.]),x0*16,0)
        R=[]
        for x in range(26):
            for y in range(3,13):
                if (x0+x,y) in sol:continue
                c=q[at(x,y)].max(2);r=SP['rain'][...,:3].max(2)*(SP['rain'][...,3]>0);r=r[:,(x%2)*16:(x%2)*16+16];alt=np.roll(r,8,1)
                if max(((c-c.mean())*(z-z.mean())).mean()/(c.std()*z.std()+1e-3) for z in(r,alt))>.4:R.append((x0+x,y))
        rain(P,R)
    fx=[('tall',0,16,11),('sprout',0,72,11),('short',0,96,13),('tall',1,176,13),('sprout',0,232,13),('tall',0,288,13),('short',0,384,9)];plants(P,fx)
    txt=G[148:172,180:232];P.put(np.dstack([txt,(txt[...,0]>140)*255.]),180,148)
    p=S[46:170,88:328].copy();m=np.zeros(p.shape[:2],bool);m[10:122,8:232]=1;hi=(p.min(2)>150);m|=hi;P.put(np.dstack([p,m*255.]),48*16+88,46)
    z=S[60:172,8:112].copy();k=(np.abs(z-bg).sum(2)>60)&~teal(z)&(z[...,2]<z[...,0]*1.5);P.put(np.dstack([z,k*255.]),48*16+8,60)
    z=S[60:176,320:416].copy();k=(np.abs(z-bg).sum(2)>90)&((z[...,2]<z[...,0]*2));P.put(np.dstack([z,k*255.]),48*16+320,60)
    wl=LIB[fitted('A',{(20,14)},192,15)[20,14]]
    for x,y in W((26,9,47,14),(36,0,47,8),(74,0,79,14)):P.put(G[at(20+(x%5),min(9+max(0,y-9),14))] if y>=9 and x<36 else wl,x*16,y*16)
    a=Area(P.a,sol,theme='Futuristic',name='Sub3',dy=1,pages=5,**KW);a.scenery(alpha=P.m)
    a.mapobj(1001,3,9,Direction=1,Length=2,UseAsExitIndex=1,Color=2);a.obj(6023,13*16,13*16,PairIndex=1,Locked=True,StageName='');a.obj(6023,61*16,13*16,PairIndex=1,StageName='');a.mapobj(1011,35,8)
    a.kind('ShockedAmp',[SP['wow0'],SP['wow1']],delay=12,Behavior=0,HitBoxWidth=2,HitBoxHeight=2,CanHurtPlayer=False,**SAFE);a.enemy('ShockedAmp',23*16,9*16);a.obj(6029,31*16,9*16);return a
if __name__=='__main__':
    import time;T0=time.time()
    for n in('Futuristic','FuturisticShadow'):PX[n]=dict(colours=72,near=1.2,sharp=0.)
    m=np.load(Y+'arc.npz')['m'];c=np.stack([m[:,k*512:k*512+512] for k in range(3)]).astype(int).sum(0)>1;c=np.concatenate([c]*2,1);c=np.concatenate([c,c[-1:].repeat(16,0)])
    lay=lambda col:np.dstack([np.broadcast_to(np.array(col,np.float32),c.shape+(3,)),c*255.])
    theme('Futuristic',(5,11,19),layer=lay((3,79,132)),tiles={64:WHITE});theme('FuturisticShadow',(14,50,86),layer=lay((0,105,165)),tiles={64:WHITE});L=[]
    for f in(lab,shadow,wander,end):L.append(f());print(f.__name__,round(time.time()-T0,1),'s')
    import pack
    lay2=pack.far('Futuristic','Futuristic')
    for n,sh,e in(('Futuristic','Futuristic',0),('FuturisticDark','Futuristic Dark',6)):pack.make(n,L[0],sh,[lay2],(5,11,19),env=e,extra={64:WHITE,65:np.dstack([SP['white'][2][...,:3],np.full((16,16),255.)])})
    write('Futuristic Frenzy (recreation)',"TheLBcats (recreated from the author's own video)",L,[(56,8*16),(4*16,2*16),(9*16,10*16),(4*16,8*16)])
