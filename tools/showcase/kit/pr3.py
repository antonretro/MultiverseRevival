"""Prehistoric Panic, from the author's own HD video: five areas, every block where it stands in the video, drawn with the author's own tiles
(the bonus room shows the whole tile sheet), creatures cut from the same sheet."""
import sys;sys.path.insert(0,'C:/mvr_video/work/kit')
from kb import *
from scipy import ndimage as nd
import pickle
Y='C:/mvr_video/yt/pr/';W=rects
SP=pickle.load(open(Y+'spr.pkl','rb'));LAY=pickle.load(open(Y+'layers.pkl','rb'))
SKY=np.array((255,205,202),np.float32);NIGHT=np.array((47,47,47),np.float32)
F_=np.load(Y+'mF.npz')['m'][...,:3].astype(np.float32)
SHEET=[F_[y*16:y*16+16,x*16+8:x*16+24] for y in range(4,11) for x in range(0,8)]
_L={};_g=np.stack(np.meshgrid(*[np.arange(86)*3.+1]*3,indexing='ij'),-1).reshape(-1,3).astype(np.float32)
def near(m,L,t):
    """is a pixel close to one of the colours (looked up in a table)"""
    P=np.array(L,np.float32).reshape(-1,3);k=(P.tobytes(),t)
    if k not in _L:
        b=np.zeros(len(_g),bool)
        for p in P:b|=np.abs(_g-p).sum(1)<t
        _L[k]=b.reshape(86,86,86)
    q=(np.clip(m,0,255)/3).astype(np.intp);return _L[k][q[...,0],q[...,1],q[...,2]]
FAR={'A':[(255,205,202),(3,151,18),(26,92,0),(64,104,0),(0,108,48),(0,108,60),(200,229,240),(176,212,232),(20,132,40),(40,165,60)],
     'B':[(3,151,18),(0,108,48),(0,108,60),(0,105,55),(200,229,240),(176,212,232),(143,188,204),(26,92,0),(47,47,47)],
     'C':[(255,205,202),(213,243,228),(234,224,215),(200,229,220)],
     'D':[(255,205,202),(116,116,111),(195,177,149),(79,75,75),(163,157,145),(200,229,240),(176,212,232)]}
_q=np.concatenate([F_[4*16:11*16,8:8*16+8].reshape(-1,3),F_[11*16:13*16,8:6*16+8].reshape(-1,3),SP['rex0'][:0].reshape(-1,4)[:,:3]]);_u,_n=np.unique((_q//6).astype(int),axis=0,return_counts=True);FG=(_u[_n>3]*6+3).astype(np.float32);FG=FG[~near(FG,[(255,205,202),(213,243,228)],40)]
def extra(n,*R):
    """more colours of things that stand in the level: signs, curls, pipes ..."""
    global FG
    M=np.load(Y+n+'.npz')['m'][...,:3].astype(np.float32)
    for x0,y0,x1,y1 in R:
        u,c=np.unique((M[int(y0*16):int(y1*16),int(x0*16):int(x1*16)].reshape(-1,3)//6).astype(int),axis=0,return_counts=True);u=(u[c>2]*6+3).astype(np.float32);FG=np.concatenate([FG,u[~near(u,[(3,151,18),(255,205,202),(213,243,228),(26,92,0),(64,104,0),(0,108,54),(200,229,240)],36)]])
extra('mA',(3,17,6,20),(16,13,17,15),(35,9,36,10));extra('mE',(29,8,35,13));extra('mC',(61,10.4,62.4,12))
WALL=np.load(Y+'mA.npz')['m'][13*16:14*16,20*16:21*16,:3].astype(np.float32)
def farmask(A,k,keep=()):
    n=near(A,FAR[k],22);f=np.zeros(n.shape,bool)
    for i in range(0,len(A),32):f[i:i+32]=near(A[i:i+32],FG,24)
    if k=='B':                                              # anything between the day's and the night's sky
        v=NIGHT-SKY;t=np.clip(((A-SKY)@v)/(v@v),0,1);q=np.abs(A-(SKY+t[...,None]*v)).sum(2)<20;q[:,:30*16]=False;q[:,42*16:]=False;n|=q
    s=n|~(f|nd.binary_dilation(f&~n,np.ones((3,3)),iterations=2));lb,m=nd.label(~s,np.ones((3,3)));z=np.bincount(lb.ravel());s|=z[lb]<40
    h=nd.binary_opening(s,np.ones((2,2)));s&=nd.binary_dilation(h,iterations=1)|n           # single holes inside a thing are not holes
    for x,y in keep:c=np.s_[y*16:y*16+16,x*16:x*16+16];s[c]=near(A[c],FAR[k][:2] if k!='B' else [tuple(SKY)],40)
    return s
def build(A,no,solid,semi,k,fixs=(),sky=(),keep=(),dirt=()):
    """clean picture and what is see-through. fixs: cells to repaint; sky: cells with nothing in front of the far layer; keep: words and the like"""
    h,w=A.shape[0]//16,A.shape[1]//16;A=A.copy();A[-3:]=A[-4];cell=lambda x,y:A[y*16:y*16+16,x*16:x*16+16];cls=lambda x,y:'#' if (x,y) in solid else '-' if (x,y) in semi else '.'
    un={(x,y) for y in range(h) for x in range(w) if no[y*16:y*16+13,x*16:x*16+16].mean()>.02};fix=(set(fixs)|un)-set(sky)-set(keep)
    sig=lambda x,y:''.join(cls(min(max(x+a,0),w-1),min(max(y+b,0),h-1)) for b in(-1,0,1) for a in(-1,0,1))
    P={}
    for y in range(h):
        for x in range(w):
            if (x,y) not in fix and (x,y) not in sky and (x,y) not in keep:P.setdefault(sig(x,y),[]).append((x,y))
    def pick(L,x,y):
        """the look most of them share"""
        q=[c for c in L if (c[0]-x)%2==0 and (c[1]-y)%2==0] or L;q=q[:80];V=np.stack([cell(*c) for c in q]).reshape(len(q),-1);D=np.abs(V[:,None]-V[None]).mean(2);return q[int((D<6).sum(1).argmax())]
    s=farmask(A,k,keep);B=A.copy()
    for x,y in sky:s[y*16:y*16+16,x*16:x*16+16]=True
    PINK=np.array((255,0,255),np.float32);C=np.where(s[...,None],PINK,B);at=lambda x,y:np.s_[y*16:y*16+16,x*16:x*16+16];pool={}
    DIRT=[(x,y) for x,y in P.get('.........',[]) if near(cell(x,y),[(115,79,46),(150,110,78)],40).mean()>.99];one=cell(*pick(DIRT,0,0)) if DIRT else None
    for x,y in set(dirt)-set(sky):
        if one is not None and 0<=y<h:B[at(x,y)]=one;C[at(x,y)]=one;s[at(x,y)]=False;fix.discard((x,y))
    for g,L in P.items():
        if g[4]!='.':continue
        for c in L:
            q=C[at(*c)]
            if near(q,[(115,79,46),(150,110,78),(0,0,0),(255,0,255),(120,80,50)],44).mean()>.985:pool.setdefault((np.abs(q-PINK).sum(2)<9).tobytes()+(q.sum(2)<60).tobytes(),c)
    cand=[(0.,None,None)]+[(4. if near(C[at(*c)],[(115,79,46),(150,110,78)],40).mean()>.99 else 9.,c,C[at(*c)].copy()) for c in pool.values()];cand[0]=(0.,None,np.zeros((16,16,3),np.float32)+PINK)
    for x,y in fix:
        if cls(x,y)=='.':continue
        c=cls(x,y);L=P.get(sig(x,y)) or [q for g,v in P.items() if g[4]==c and sum(i==j for i,j in zip(g,sig(x,y)))>=7 for q in v] or [q for g,v in P.items() if g[4]==c for q in v]
        q=pick(L,x,y);B[at(x,y)]=cell(*q);s[at(x,y)]=s[at(*q)];C[at(x,y)]=C[at(*q)]
    left={c for c in fix if cls(*c)=='.' and 0<=c[0]<w and 0<=c[1]<h}
    R=((-1,0,np.s_[:,0],np.s_[:,15]),(1,0,np.s_[:,15],np.s_[:,0]),(0,-1,np.s_[0],np.s_[15]),(0,1,np.s_[15],np.s_[0]))
    def rim(x,y):return [(m,C[at(x+a,y+b)][o].copy()) for a,b,m,o in R if 0<=x+a<w and 0<=y+b<h and (x+a,y+b) not in left and not((a or b) and cls(x+a,y+b)!='.' and not(b==1 and False))]
    while left:
        x,y=max(left,key=lambda c:len(rim(*c)));r=rim(x,y);b=min(cand,key=lambda c:c[0]+(sum(np.minimum(np.abs(c[2][m]-o).sum(1),255).mean() for m,o in r)/len(r) if r else 0))
        C[at(x,y)]=b[2];s[at(x,y)]=np.abs(b[2]-PINK).sum(2)<9;B[at(x,y)]=b[2];left.discard((x,y))
    for x,y in solid:
        if k!='B':s[at(x,y)]&=near(B[at(x,y)],FAR[k][:2],16)|(np.abs(B[at(x,y)]-PINK).sum(2)<9)
        else:s[at(x,y)]=False
    T=np.stack(SHEET).reshape(len(SHEET),-1);al=np.where(s,0,1).astype(np.float32);n=0
    for y in range(h):
        for x in range(w):
            c=B[at(x,y)]
            if (x,y) not in keep and not s[at(x,y)].any():
                d=np.abs(T-c.reshape(1,-1)).mean(1);i=int(d.argmin())
                if d[i]<9:c[:]=SHEET[i];n+=1
    B[al==0]=(115,79,46);print(k,'cells from the sheet',n,'of',h*w);return B,al
def grid(n,rows,cols,top=0,dx=0):
    M=np.load(Y+n+'.npz')['m'];o=np.zeros((rows*16,cols*16,M.shape[2]),np.float32);q=M[:(rows-top)*16,dx:dx+cols*16];o[top*16:top*16+len(q),:q.shape[1]]=q
    no=o[...,:3].sum(2)<1 if M.shape[2]==3 else o[...,3]<=0;return o[...,:3],no
def up(S,d=6):return {(x,y+d) for x,y in S}
HIT=dict(AbleToFlip=False,CanBeEaten=False,OnHitFireBall=3,OnHitIceBall=2,OnHitBoomerang=3,OnHitShell=3,OnHitObject=3)
def kinds(a):
    a.kind('BabyRex',[SP['rex0'],SP['rex1']],Behavior=2,WalkStyle=1,WalkSpeed=.4,HitBoxWidth=14,HitBoxHeight=14,OnStomp=3)
    a.kind('RexEgg',[SP['egg0'],SP['egg1'],SP['egg2']],delay=20,Behavior=0,HitBoxWidth=14,HitBoxHeight=15,OnStomp=3,TransformCondition=3,TransformConditionValue=80.,TransformID='BabyRex')
    for n,p in(('BouncyFlower','orange'),('BouncyFlowerPink','pink')):
        a.kind(n,[SP[p+'0']],Behavior=3,FlyStyle=7,FlyAngle=90.,FlySpeed=.16,FlyDistance=8.,HitBoxWidth=28,HitBoxHeight=24,OnStomp=2,OnHitSpinJump=2,CanHurtPlayer=False,HP=9999,**HIT)
        a.kind(n+'Drift',[SP[p+'0']],Behavior=3,FlyStyle=1,FlyAngle=180.,FlySpeed=.2,FlyDistance=0.,HitBoxWidth=28,HitBoxHeight=24,OnStomp=2,OnHitSpinJump=2,CanHurtPlayer=False,HP=9999,**HIT)
    a.kind('BlueButterfly',[SP['blue0'],SP['blue1']],Behavior=3,FlyStyle=7,FlyAngle=20.,FlySpeed=.25,FlyDistance=20.,HitBoxWidth=8,HitBoxHeight=8,CanHurtPlayer=False,OnStomp=0,**HIT)
    a.kind('GreenButterfly',[SP['green0'],SP['green1']],Behavior=3,FlyStyle=7,FlyAngle=160.,FlySpeed=.25,FlyDistance=18.,HitBoxWidth=8,HitBoxHeight=8,CanHurtPlayer=False,OnStomp=0,**HIT)
    a.kind('PiranhaRoot',[SP['base0'],SP['base1']],delay=16,Behavior=0,HitBoxWidth=2,HitBoxHeight=2,CanHurtPlayer=False,OnStomp=0,**HIT)
def plant(a,x,by,lo,hi,front=True):
    """a Pokey Piranha whose root's middle is at (x,by) tiles; its head's middle goes from lo up to hi (tiles). Every part swings by its own share."""
    D=(lo-hi)*16;t=dict(OnStomp=1,OnHitSpinJump=1,CanHurtPlayer=True);sp=.7 if D>40 else .55;n=6 if D>40 else 5;g='Tall' if D>40 else ''
    a.kind('PokeyPiranha'+g,[SP['open'],SP['shut']],delay=16,Behavior=3,FlyStyle=7,FlyAngle=90.,FlySpeed=sp,FlyDistance=D,HitBoxWidth=22,HitBoxHeight=24,**t,**HIT)
    for i in range(1,n+1):
        f=i/(n+.8);a.kind(f'PiranhaStem{g}{i}',[SP['stem']],Behavior=3,FlyStyle=7,FlyAngle=90.,FlySpeed=round(sp*f,3),FlyDistance=round(D*f,2),HitBoxWidth=10,HitBoxHeight=11,**t,**HIT)
        a.enemy(f'PiranhaStem{g}{i}',x*16,(by-(by-lo)*f)*16+6)
    a.enemy('PokeyPiranha'+g,x*16,lo*16+16);a.enemy('PiranhaRoot',x*16,by*16+16)
def flowers(a,*L):
    for x,y,p in L:a.enemy('BouncyFlowerPink' if p=='p' else 'BouncyFlower',x*16,y*16+6)
def flies(a,*L):
    for x,y,p in L:a.enemy('BlueButterfly' if p=='b' else 'GreenButterfly',x*16,y*16+4)
KW=dict(MaxHP=6,InitialHP=3)
# ---- A: the jungle. Rows as in the video's map; the area has six rows more on top
A_solid=W((0,20,5,24),(6,19,11,24),(12,23,17,24),(18,19,23,24),(24,11,29,24),(30,10,35,24),(36,23,38,24),(39,24,40,24),(30,0,39,1),(30,2,35,3),(45,4,50,15),(54,20,59,24),(60,19,65,24),(69,12,74,24),(78,8,83,15),(84,12,89,15),
 (93,12,98,24),(90,20,92,24),(99,4,104,24),(105,12,108,24),(109,8,112,24),(113,12,116,24),(117,4,122,24),(123,15,124,24),(125,12,130,24),(131,23,132,24),(133,20,138,24),(109,0,112,3),(135,0,138,11),(145,12,150,15),(157,8,162,15),(169,14,175,24),(157,20,168,24))
A_semi=W((12,15,17,15),(18,7,20,7),(18,11,23,11),(36,10,41,10),(39,14,44,14),(36,18,41,18),(51,4,56,4),(51,12,53,12),(63,4,65,4),(63,12,68,12),(66,16,68,16),(45,22,50,22),(75,22,80,22),(84,22,89,22),(90,12,92,12),(90,16,92,16),(142,12,144,12),(151,12,156,12),(139,16,144,16),(163,14,168,14))
A_donut=W((15,11,17,11),(42,4,44,4),(42,22,44,22),(51,22,53,22),(66,20,68,20),(84,8,86,8),(75,12,77,12),(96,4,98,4),(90,6,92,6),(132,8,134,8),(139,4,141,4),(142,8,144,8),(141,22,144,22),(151,22,154,22))
A_q={(14,19),(23,15),(57,12),(91,8),(98,8),(91,2)};A_brick={(57,16),(89,8),(93,8)};A_flip={(12,19),(13,19)}
A_coin=[(8,17),(9,17),(20,17),(21,17),(37,16),(38,16),(42,12),(43,12),(57,7),(58,7),(65,10),(66,10),(77,20),(78,20),(84,7),(84,11),(86,20),(87,20),(99,9),(101,2),(102,2),(110,6),(111,6),(147,17),(148,17)]
A_pink=[(19,12),(82,18),(161,18)]
A_plant=[(33,12,9.7,7.9),(48,24,21.7,19.9),(63,21,17.2,15.4),(81,9.9,6.2,4.8),(82.5,23.9,21.6,19.8),(107,14,8.6,6.9),(115,14,8.4,6.9),(128,14,10.2,8.6),(136,22,18.2,16.4),(148,14,11.7,8.1),(148,24,21.7,20.1),(160,10.1,7.8,6)]
A_egg=[(13.5,14),(55.5,19),(70.5,11),(88.5,11),(94.5,11),(143.5,15),(155.5,11)]
def around(P,eggs,extra=()):
    o=set(extra)
    for x,by,lo,hi in P:o|=W((int(x-1.05),int(hi-1.6),int(x+.95),int(by+1)))
    for x,y in eggs:o|=W((int(x-.5),int(y-.3),int(x+.45),int(y+.5)))
    return o
def pipecells(L):
    o=set()
    for x,y,d,n in L:o|=W((x,y,x+1,y+n-1)) if d==1 else W((x,y-n+1,x+1,y)) if d==4 else W((x,y,x+n-1,y+1))
    return o
A_pipe=[(39,22,1,3),(28,1,4,2),(123,8,1,7),(131,16,1,7),(167,18,2,2),(173,12,2,2)]
def jungle():
    M,no=grid('mA',25,176);M[:,175*16:]=M[:,174*16:175*16];no[:,175*16:]=no[:,174*16:175*16];d=6;A=np.concatenate([np.tile(M[:16],(d,1,1)),M]);no=np.concatenate([np.tile(no[:16],(d,1)),no])
    top={(x,-1-i) for i in range(d) for x in(*range(30,40),*range(109,113),*range(135,139))};sol=A_solid|top;fix=around(A_plant,A_egg,A_donut|A_q|A_brick|A_flip|set(A_coin)|set(A_pink)|pipecells(A_pipe)|W((102,15,124,24),(91,0,91,1),(14,18,14,18),(63,2,65,3),(9,5,16,9),(11,5,13,6),(66,5,79,10),(2,10,4,12)))|W((157,8,162,9))|{(28,-i) for i in range(1,7)}|{(29,-i) for i in range(1,7)}
    sky=W((57,11,57,11),(0,-6,15,9),(66,2,78,10),(0,10,3,16),(139,-6,175,9),(67,0,79,2),(46,-6,78,2),(58,3,61,4),(48,1,62,2),(129,7,134,7),(129,8,131,8))-W((51,1,53,3),(55,3,55,3),(157,8,162,9))
    B,al=build(A,no,up(sol),up(A_semi),'A',fixs=up(fix),sky=up(sky),dirt=up(W((46,23,50,24),(146,17,150,24),(57,10,57,10))))
    a=Area(B,up(sol),up(A_semi),theme='Prehistoric',dy=1,pages=11,vpages=2,Time=500,**KW);a.scenery(alpha=al);kinds(a)
    a.tile(64,*up(A_donut));a.tile(2,*up(A_q));a.tile(1,*up(A_brick));a.tile(152,*up(A_flip));a.item(2001,*up(A_coin));a.item(2024,*up(A_pink));a.item(2037,(64,8));a.item(2022,(91,8),(57,18))
    for x,by,lo,hi in A_plant:plant(a,x,by+d,lo+d,hi+d)
    for x,y in A_egg:a.enemy('RexEgg',x*16,(y+d+1)*16)
    for x,y in((88.6,12),(86.2,12),(92.4,12)):a.enemy('BabyRex',x*16,(y+d)*16)
    flies(a,(6.9,22.7,'b'),(8,22,'g'),(37.5,14,'b'),(41,14,'b'),(57.8,10.9,'g'),(76,18,'b'),(98,12.9,'g'),(96.5,15.5,'b'),(116,17.2,'g'),(124,8,'b'),(144,19.8,'g'),(166,17,'b'))
    a.mapobj(1003,1,25);a.mapobj(1011,175,16)
    a.mapobj(1001,39,28,Direction=1,Length=3,PipeType=2,ExitIndex=1);a.mapobj(1001,28,7,Direction=4,Length=8,UseAsExitIndex=1)
    a.mapobj(1001,123,14,Direction=1,Length=7,PipeType=2,ExitIndex=2);a.mapobj(1001,131,22,Direction=1,Length=7,UseAsExitIndex=2);a.mapobj(1001,173,18,Direction=2,Length=3)
    a.mapobj(1001,167,24,Direction=2,Length=2,PipeType=4,StageName='Sub1',ExitIndex=1,Color=1);return a
# ---- B: the hill, where the rain starts
B_solid=W((4,5,9,10),(8,11,9,14),(10,11,15,14),(16,5,21,10),(16,11,17,14),(28,5,33,14),(34,9,39,14),(55,9,60,14),(61,13,63,14),(69,0,80,1),(89,11,94,14),(101,13,103,14),(104,7,111,14))
B_semi=W((0,7,3,7),(10,7,15,7),(24,7,27,7),(40,11,45,11),(49,11,54,11));B_donut=W((22,10,23,10),(18,14,23,14),(46,11,48,11))
B_q={(18,1),(19,1),(47,1),(75,4),(6,1),(7,1)};B_brick={(46,1),(48,1)}
B_coin=[(57,7),(58,7),(84,7),(84,11),(99,9),(106,5)];B_pink=[(19,12)]
B_plant=[(1,14,7.1,5),(25,14,10.9,7),(43,14,10.9,7),(52,14,10.9,7),(70,14,10.2,8.4),(80,14,10.9,7.2),(92,13,9.1,7.4)]
B_flower=[(47.5,9,'o'),(65.5,13,'o'),(84.5,9,'o'),(75.5,11,'p'),(84.5,13,'p'),(99.5,11,'p')]
B_pipe=[(12,9,1,2),(67,3,4,4),(87,13,1,2),(95,13,1,2)]
def hill():
    A,no=grid('mB',15,112);A[:,107*16:]=A[:,106*16:107*16].repeat(5,1) if 0 else np.tile(A[:,105*16:107*16],(1,3,1))[:,:5*16];no[:,107*16:]=np.tile(no[:,105*16:107*16],(1,3))[:,:5*16]
    fix=around(B_plant,[(38.5,8),(59.5,8)],B_donut|B_q|B_brick|set(B_coin)|set(B_pink)|pipecells(B_pipe)|W((103,11,103,12),(12,5,14,6),(48,0,48,2)))
    for x,y,p in B_flower:fix|=W((int(x-1),int(y-1),int(x+.6),int(y)))
    B,al=build(A,no,B_solid,B_semi,'B',fixs=fix,keep=W((5,3,9,4)),sky=W((0,0,3,5),(4,0,27,2),(21,11,23,13),(22,8,23,9),(34,0,57,3),(38,3,54,6),(83,7,85,14),(74,9,76,11),(64,11,66,13),(98,9,100,11),(74,2,76,4)),dirt=W((0,8,2,14),(24,8,26,14),(41,12,45,14),(50,12,54,14),(68,5,72,14),(78,6,82,14),(90,6,93,10)))
    a=Area(B,B_solid,B_semi,theme='PrehistoricHill',name='Sub1',dy=1,pages=7,**KW);a.scenery(alpha=al);kinds(a)
    a.tile(64,*B_donut);a.tile(2,*B_q);a.tile(1,*B_brick);a.item(2001,*B_coin);a.item(2024,*B_pink);a.item(2047,(103,12));a.item(2022,(47,1),(75,4))
    for x,by,lo,hi in B_plant:plant(a,x,by,lo,hi)
    flowers(a,*B_flower)
    for x,y in((38.5,8),(59.5,8)):a.enemy('RexEgg',x*16,(y+1)*16)
    for x,y in((43.9,11),(52,11),(57,9)):a.enemy('BabyRex',x*16,y*16)
    flies(a,(4.2,4.3,'g'),(10.2,2.3,'g'),(15.9,3.1,'g'),(26.4,3.2,'b'),(38.6,6.9,'g'),(47.6,9.9,'g'),(62,3.9,'g'),(63.7,9,'b'),(74.5,2.6,'b'),(89,2,'g'),(94,10,'b'),(103,11.2,'g'))
    a.mapobj(1001,12,9,Direction=1,Length=2,UseAsExitIndex=1,Color=1);a.mapobj(1001,67,3,Direction=4,Length=4,UseAsExitIndex=2);a.mapobj(1001,87,13,Direction=1,Length=2,PipeType=2,ExitIndex=2);a.mapobj(1001,95,13,Direction=1,Length=2,PipeType=4,StageName='Sub2',ExitIndex=1,Color=1)
    a.obj(6018,13*16,7*16);a.obj(6039,72*16,240,WithDarkSky=True,Width=76,Height=0);a.mapobj(1011,111,8);return a
# ---- C: the coin sky, which moves on by itself
C_solid=W((54,11,59,14),(64,11,67,14))
C_coin=[(x,y) for y0,L in((1,(7,8,9,13,14,15,31,32,33,37,38,39)),(3,(16,17,18,22,23,24,28,29,30,34,35,36,40,41,42)),(5,(4,5,6,19,20,21,25,26,27))) for x in L for y in(y0,y0+1)]+[(11,9),(17,9),(23,9),(29,9),(35,9),(41,9),(20,11),(26,11),(32,7),(38,7),(8,7),(14,7)]
C_flower=[(5.5,11,'o'),(11.5,11,'o'),(17.5,11,'o'),(23.5,11,'o'),(29.5,11,'o'),(35.5,11,'o'),(41.5,11,'o'),(8.5,9,'p'),(14.5,9,'p'),(32.5,9,'p'),(38.5,9,'p'),(20.5,13,'p'),(26.5,13,'p'),(32.5,13,'p'),(48.5,11,'p')]
def coins():
    A,no=grid('mC',15,80);A[:,67*16:]=np.tile(A[:,66*16:67*16],(1,13,1));no[:,67*16:]=True;fix=set(C_coin)|W((1,13,2,14),(61,13,62,14),(31,10,33,12),(48,9,48,9),(66,3,67,3),(66,7,67,7),(57,9,58,10))
    for x,y,p in C_flower:fix|=W((int(x-1),int(y-1),int(x+.6),int(y)))
    sol=C_solid|W((68,0,79,14))
    B,al=build(A,no,C_solid,set(),'C',fixs=fix,dirt=W((28,10,31,11),(27,12,33,14),(16,8,18,11)),sky=W((0,0,13,10),(1,11,8,14),(20,0,31,2),(26,3,45,8),(30,0,66,4),(50,5,66,10),(60,11,63,12),(68,0,79,14),(60,13,60,14),(63,13,63,14))-W((55,10,58,10),(61,10,62,11)))
    for x in range(68,80):
        for y in range(15):B[y*16:y*16+16,x*16:x*16+16]=WALL;al[y*16:y*16+16,x*16:x*16+16]=1
    a=Area(B,sol,set(),theme='PrehistoricSky',name='Sub2',dy=1,pages=5,AutoScroll=2,**KW);a.scenery(alpha=al);kinds(a);a.item(2001,*C_coin);a.tile(152,(66,3),(66,7));a.item(2038,(32,11));a.item(2024,(48,9));flowers(a,*C_flower)
    flies(a,(.9,.9,'b'),(2.1,8,'b'),(5.9,6,'b'),(7.1,10.2,'g'),(12,8.1,'g'),(44.6,.7,'g'),(48.8,2.8,'g'))
    a.mapobj(1001,1,13,Direction=1,Length=2,UseAsExitIndex=1,Color=1);a.mapobj(1001,61,13,Direction=1,Length=2,PipeType=4,StageName='Sub3',ExitIndex=1,Color=1);a.obj(6018,57*16,11*16);a.mapobj(1011,67,8);return a
# ---- D: the river of flowers
D_solid=W((0,0,7,1),(0,2,3,5),(4,2,7,3),(8,0,11,1),(20,0,27,1),(48,11,53,14),(98,0,103,2) if 0 else (98,3,103,4),(104,0,109,6),(92,11,97,14))
D_semi=W((0,11,3,11),(10,11,15,11),(98,11,103,11),(92,3,97,3),(110,7,111,7))
D_q={(51,7)};D_brick={(49,7)}
D_coin=[(23,11),(24,11),(33,11),(34,11),(43,11),(44,11),(85,7),(107,11),(108,11)]
D_pink=[(97,1)]
D_plant=[(19,14,10.2,8.4),(29,14,10.9,7),(39,14,10.2,8.4),(58,14,11.7,9.9),(63,14,10.9,7),(68,14,11.5,9.9),(73,14,10.2,8.4),(78,14,10.2,8.4),(83,14,10.9,7.1),(88,14,11.7,10.2)]
D_flower=[(26.5,9,'p'),(36.5,5,'p'),(41.5,9,'p'),(65.5,9,'p'),(75.5,11,'p'),(75.5,4,'p'),(85.5,9,'p')]
def river():
    A,no=grid('mD',15,112);A[:,111*16:]=A[:,110*16:111*16];no[:,111*16:]=no[:,110*16:111*16]
    fix=around([(x,by,lo,hi) for x,by,lo,hi in D_plant],[],D_q|D_brick|set(D_coin)|set(D_pink)|pipecells([(12,3,4,4),(102,1,2,2)]));sky=W((17,2,17,14)) if 0 else set()
    for x,y,p in D_flower:fix|=W((int(x-1),int(y-1),int(x+.6),int(y)))
    fix|=W((13,9,15,10))
    # the lowest rows between the banks: only mountains and flowers in the video
    bank=W((0,11,3,14),(6,10,15,14),(48,11,53,14),(92,11,103,14),(109,7,111,14));pil=set();sky=W((0,12,111,14),(17,8,47,14),(54,6,91,14),(30,2,41,10))-bank
    P={}
    for cx in(5.6,16.6,30.5,41.5,64.5,75.5,90.5,106.5):pil|={(x,y) for x in(int(cx-.75),int(cx+.7)) for y in range(15)}
    M0=A.copy();B,al=build(A,no,D_solid,D_semi,'D',fixs=fix,sky=sky,keep=W((100,10,102,10)))
    cx=int(30.5*16)+6;q=M0[16:80,cx-18:cx+18];p=np.where(np.abs(q[:32]-SKY).sum(2,keepdims=True)<np.abs(q[32:]-SKY).sum(2,keepdims=True),q[32:],q[:32]);hole=near(p,[tuple(SKY)],50)
    for c in(5.6,16.6,30.5,41.5,64.5,75.5,90.5,106.5):
        for y0 in range(0,240,32):
            x0=int(c*16)-12;b=np.s_[y0:min(240,y0+32),x0:x0+36];n=B[b].shape[0];z=(al[b]==0)&~hole[:n];B[b]=np.where(z[...,None],p[:n],B[b]);al[b]=np.where(z,1,al[b])
    # stone pillars go down into the river: one clean pillar, repeated
    a=Area(B,D_solid,D_semi,theme='PrehistoricRiver',name='Sub3',dy=1,pages=7,**KW);a.pil=pil;a.scenery(alpha=al);kinds(a)
    a.tile(2,*D_q);a.tile(1,*D_brick);a.item(2001,*D_coin);a.item(2024,*D_pink);a.item(2022,(51,7))
    for x,by,lo,hi in D_plant:plant(a,x,by,lo,hi)
    flowers(a,*D_flower,(89.5,7,'p'))      # the last one is ours: in our game the bounce to the ledge is half a tile shorter than in the video
    a.kind('FloatingFlower',[SP['orange0']],Behavior=3,FlyStyle=7,FlyAngle=180.,FlySpeed=.7,FlyDistance=64.,HitBoxWidth=28,HitBoxHeight=24,OnStomp=2,OnHitSpinJump=2,CanHurtPlayer=False,HP=9999,**HIT);a.kind('FloatingFlowerPink',[SP['pink0']],Behavior=3,FlyStyle=7,FlyAngle=180.,FlySpeed=.7,FlyDistance=64.,HitBoxWidth=28,HitBoxHeight=24,OnStomp=2,OnHitSpinJump=2,CanHurtPlayer=False,HP=9999,**HIT)
    for x in(*range(17,44,4),*range(54,88,4)):a.enemy('FloatingFlower',x*16+8,13*16+3);a.enemy('FloatingFlowerPink',x*16+40,13*16+11)
    flies(a,(7.6,5.3,'g'),(6.6,9.2,'b'),(24,9.9,'g'),(21,8.8,'b'),(34.8,9.6,'b'),(43.4,12.2,'b'),(48.2,10,'g'),(55.4,3,'g'),(66.3,7,'b'),(73.5,8.3,'g'),(78.5,1.2,'g'),(84.5,2.2,'g'),(91.6,.4,'g'),(95.5,5.3,'g'),(108.5,10.2,'b'))
    a.mapobj(1001,12,3,Direction=4,Length=4,UseAsExitIndex=1,Color=1);a.mapobj(1001,102,1,Direction=2,Length=2,PipeType=4,StageName='Sub4',ExitIndex=1);a.mapobj(1011,111,8);return a
# ---- E and F: the goal, and beside it the bonus room behind the door
def end():
    E_,n1=grid('mE',15,36);F,n2=grid('mF',15,26);wd=80;A=np.zeros((240,wd*16,3),np.float32);no=np.ones((240,wd*16),bool);A[:,:576]=E_;no[:,:576]=n1;A[:,48*16:74*16]=F;no[:,48*16:74*16]=n2
    A[:,36*16:48*16]=np.tile(A[:,35*16:36*16],(1,12,1));no[:,36*16:48*16]=True;A[:,74*16:]=np.tile(A[:,73*16:74*16],(1,6,1));no[:,74*16:]=True
    E_sol=W((0,11,1,14),(4,11,5,14),(6,13,17,14),(26,13,35,14));F_sol=W((48,13,73,14));sol=E_sol|F_sol
    fix=pipecells([(2,3,4,4),(2,9,1,6)])|W((11,11,11,12),(26,3,26,12),(25,3,25,4),(27,3,28,3),(60,11,61,13));sky=W((6,0,17,8),(18,0,25,10),(27,0,33,4),(12,9,17,11),(47,0,52,2),(48,0,79,2),(56,3,79,3),(26,2,26,12),(27,2,27,4),(25,2,25,4),(71,6,79,11),(60,11,61,12),(6,9,9,11))
    kp=W((10,9,13,10),(48,2,73,12));A[no]=SKY;hide=np.zeros(no.shape,bool);hide[int(5.6*16):,int(71.6*16):74*16]=1;hide[13*16:]=0;hide[8*16:13*16,int(70.8*16):74*16]=1;A[hide]=SKY
    B,al=build(A,no,sol,set(),'C',fixs=fix,sky=sky-kp|W((60,11,61,12)),keep=kp-W((60,11,61,12)));cell=lambda x,y:np.s_[y*16:y*16+16,x*16:x*16+16]
    for x in(*range(36,48),*range(74,80)):
        for y in range(15):B[cell(x,y)]=WALL;al[cell(x,y)]=1
    for x in range(48,74):
        for y in(13,14):al[cell(x,y)]=1
    sol|=W((36,0,47,14),(74,0,79,14));a=Area(B,sol,set(),theme='PrehistoricSky',name='Sub4',dy=1,pages=5,**KW);a.scenery(alpha=al);kinds(a)
    a.mapobj(1001,2,3,Direction=4,Length=4,UseAsExitIndex=1);a.mapobj(1001,2,9,Direction=1,Length=6,Color=3)
    a.obj(6023,12*16,13*16,PairIndex=1,StageName='');a.obj(6023,61*16,13*16,PairIndex=1,StageName='');a.obj(6001,26*16+8,13*16)
    flies(a,(.9,7.9,'b'),(8.8,9.7,'b'),(10,11,'g'));flowers(a,(72.7,6.6,'o'));return a
def pillars(a):pass
def quick(A,colours=56,**k):
    C,q=pixel.palette(A[::2,::2] if A.shape[1]>1300 else A,colours);return pixel.snap(A,C,q,6),A.shape[0]*A.shape[1]//256
pixel.clean=quick
# scraps of the moving far hills and of passing butterflies that the video left in the open parts of the stage picture
SCRAPS={None:[(337,200,452,242),(398,257,416,268),(541,205,572,246),(585,203,676,238),(655,265,720,303),(645,303,677,319),(110,312,192,384),(206,384,226,401),(870,350,952,416),(1355,200,1444,240),(1518,196,1584,284),(2188,374,2226,414),(590,428,610,454)],
 'Sub1':[(96,176,130,256),(730,184,782,200),(1560,186,1612,200),(1176,190,1230,210)],'Sub3':[(1514,34,1540,48),(1470,168,1506,178),(1734,150,1780,256),(110,60,128,200),(222,160,256,180),(78,174,85,196),(110,140,131,168),(255,160,263,192)]}
SAVE={None:[(48,360,98,424),(812,124,868,162)],'Sub2':[(965,160,1012,204)]}                      # signs and arrows
STAMP={'Sub3':[('rock',1601,164),('bones',33,97),('bones',1489,33)]};KEEP={}                                  # stones by the river are as grey as the mountains: the jungle's own ones stand in
def tidyup(a,al):
    """floating bits go; in the boxes everything that is neither dirt nor stone nor outline goes too"""
    if a.name=='Sub4':return al                                                                  # the end: words and pictures, all wanted
    al=al.copy();n=len(al);A=a.A[:n];c=A.max(2)-A.min(2);bad=((A[...,1]>A[...,0]+10)|(A.min(2)>140)|(A[...,2]>A[...,0]+10)|((A[...,0]>A[...,2]+60)&(A.max(2)>150)))
    old=al.copy();earth=near(A,[(115,79,46),(150,110,78),(120,80,50)],40);bad&=~earth
    lb,m=nd.label(al<.5);z=np.bincount(lb.ravel());hole=(z<14)&(np.arange(len(z))>0);al[hole[lb]]=1            # pinholes in grass and flowers
    for x0,y0,x1,y1 in SCRAPS.get(a.name,()):
        q=np.s_[y0:y1,x0:x1];al[q]=np.where(bad[q],0,al[q])
    sol=np.zeros(al.shape,bool)
    for x,y in a.solid:sol[max(0,y*16):y*16+16,x*16:x*16+16]=1
    white=(A.min(2)>165)&(A[...,0]>205)&(c<75)&~sol
    for _ in range(6):al[white&(al>.5)&nd.binary_dilation(al<.5,np.ones((3,3)))]=0               # the pale fringe around things
    lb,m=nd.label(al>.5,np.ones((3,3)));z=np.bincount(lb.ravel());kill=(z<260)&(np.arange(len(z))>0);al[kill[lb]]=0
    for x0,y0,x1,y1 in SAVE.get(a.name,()):al[y0:y1,x0:x1]=old[y0:y1,x0:x1]
    dirt=near(A,[(115,79,46),(150,110,78),(120,80,50)],40)&(al>.5);odd=(al>.5)&~dirt&(c>24)&~sol;lb,m=nd.label(odd,np.ones((3,3)));f=0
    for k,b in enumerate(nd.find_objects(lb),1):                                                 # coloured specks on the dirt wall
        b=tuple(slice(max(0,t.start-2),t.stop+2) for t in b);q=lb[b]==k
        if q.sum()<160:
            r=nd.binary_dilation(q,np.ones((3,3)),iterations=2)&~q
            if dirt[b][r].mean()>.8:a.A[:n][b][q]=(115,79,46);f+=1
    if a.name is None:
        for n_,(x0,y0,x1,y1) in dict(rock=(664,300,716,320),bones=(624,238,644,256)).items():
            q=np.s_[y0:y1,x0:x1];g=(c[q]<26)&(A[q].max(2)<170)&(al[q]>.5);l2,m2=nd.label(g,np.ones((3,3)));g=l2==1+int(np.argmax(np.bincount(l2.ravel())[1:]));g=nd.binary_fill_holes(g);y,x=np.nonzero(g);KEEP[n_]=(A[q][y.min():y.max()+1,x.min():x.max()+1].copy(),g[y.min():y.max()+1,x.min():x.max()+1])
    if a.name=='Sub3':a.A[198:220,94:114]=a.A[166:188,94:114];al[198:220,94:114]=al[166:188,94:114]     # a creature's ghost on the trunk
    for n_,x,y in STAMP.get(a.name,()):
        q,g=KEEP[n_];box=np.s_[y-3:y+17,x-3:x+(52 if n_=='rock' else 20)];w=al[box]>.5
        if n_=='rock':a.A[:n][box][w&(c[box]<40)]=(115,79,46);g0=al[161:178,x-3:x+52]<.5;al[161:178,x-3:x+52]=1;a.A[161:178,x-3:x+52][g0]=(115,79,46)
        elif x<900:a.A[98:114,x-3:x+20]=(115,79,46);al[98:114,x-3:x+20]=1
        else:al[box]=0
        b={'rock':176,'bones':114 if x<900 else 48}[n_];t=np.s_[b-q.shape[0]:b,x:x+q.shape[1]];a.A[:n][t][g]=q[g];al[t][g]=1
    print('   scraps',a.name,int(kill.sum()),'specks',f);return al
_scenery=Area.scenery
def _sc(s,*a,alpha=None,**k):return _scenery(s,*a,alpha=tidyup(s,alpha) if alpha is not None else None,**k)
Area.scenery=_sc
if __name__=='__main__':
    import time;T0=time.time()
    for n in('Prehistoric','PrehistoricHill','PrehistoricSky','PrehistoricRiver'):PX[n]=dict(colours=64,near=1.2,sharp=0.)
    sk=(255,205,202);only=sys.argv[1:] 
    def jungle_back():
        """the far jungle without the specks the video left in it: leaves, nuts and the two clearings stay, whole"""
        L=LAY['A'].astype(np.float32).copy();g=L[110:,:512];green=np.median(g[200:,:,:3].reshape(-1,3),0);o=np.zeros_like(g)+0;o[...]=g;c3=o[...,:3];keep=np.zeros(c3.shape[:2],bool);keep[:56]=1
        for b in((385,205,478,295),(765,155,860,242),(1445,155,1488,195),(0,345,92,428),(675,345,715,388),(915,490,956,533),(1445,490,1488,525),(1200,538,1245,580),(195,588,233,630),(243,778,285,818),(172,226,214,268),(652,134,691,169),(25,472,66,507)):keep[b[1]//3:b[3]//3+1,b[0]//3:b[2]//3+1]=1
        clear=c3[34:114,346:502].copy();far=np.abs(clear-green).sum(2)>40                       # the upper half of the right clearing; the lower one mirrors it
        for y in range(80):
            for x in range(156):
                if clear[y,x].min()>150 or (clear[y,x,2]>clear[y,x,1]):clear[y,x]=clear[y,min(155,x+3)] if x<150 else green
        clear[46:,:22]=green;clear[47:,20:29]=green;clear[72:,62:67]=green;from scipy import ndimage as nd
        lb,_=nd.label(np.abs(clear-green).sum(2)>40,np.ones((3,3)));clear[lb!=1+int(np.argmax(np.bincount(lb.ravel())[1:]))]=green;whole=np.concatenate([clear,clear[::-1]]);c3[~keep]=green
        def stamp(p,x,y):
            m=np.abs(p-green).sum(2)>40;h=min(p.shape[0],c3.shape[0]-y);c3[y:y+h,x:x+p.shape[1]][m[:h]]=p[:h][m[:h]]
        c3[36:194,346:502]=np.where(keep[36:194,346:502,None]&(np.arange(346,502)[None,:,None]>480),c3[36:194,346:502],green);stamp(whole,346,34);stamp(whole[:,::-1],44,103)
        c3[2:13,42:53]=c3[1,60];c3[18:30,498:509]=np.where((c3[18:30,498:509].min(2)<150)[...,None]&(c3[18:30,498:509,1]>c3[18:30,498:509,0]+20)[...,None],c3[18:30,498:509],c3[1,60]);L[110:,:512]=o
        if L.shape[1]>512:L[110:,512:1024]=o[:,:L.shape[1]-512]
        return L
    def lay(n,h=None):
        L=jungle_back() if n=='A' else LAY[n];L=np.concatenate([L,L],1)
        return np.concatenate([L,L[-1:].repeat(16,0)])
    theme('Prehistoric',sk,layer=lay('A'));theme('PrehistoricHill',sk,layer=lay('B'));theme('PrehistoricSky',sk,layer=lay('C'),drift=.1);theme('PrehistoricRiver',sk,layer=lay('D'))
    L=[]
    for f in(jungle,hill,coins,river,end):L.append(f());print(f.__name__,round(time.time()-T0,1),'s')
    import pack
    for k,(n,sh,dr) in enumerate((('Prehistoric','Prehistoric Jungle',0),('PrehistoricHill','Prehistoric Hills',0),('PrehistoricSky','Prehistoric Sky',.1),('PrehistoricRiver','Prehistoric River',0))):pack.make(n,L[:4],sh,[pack.far(n,n,dr)],sk,edge=lambda t:(t[...,1]>t[...,0]+25)&(t[...,1]>t[...,2]+25))
    write('Prehistoric Panic (recreation)',"TheLBcats (recreated from the author's own video)",L,[(24,26*16),(13*16,9*16),(32,13*16),(13*16,4*16),(3*16,4*16)])
