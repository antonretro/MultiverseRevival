"""Emerging Emergency: a wooden ship stage in the ice; the second half scrolls by itself with a wall of ice flames behind"""
import copy
from ee_art import *
from ee_bg import isbg
W=rects
def stage(mapf,cutf,ox,w,solid,clear):
    A,no=load(mapf,ox,0,w,15)
    with np.load(R+cutf) as z:f=z['f'][:,ox:ox+w*16];m=z['m'][:,ox:ox+w*16]
    f=np.pad(f,((0,0),(0,w*16-f.shape[1])))[:240];al=(f>.5);al[:238]&=~isbg(A.astype(int))[:238]
    al=nd.binary_closing(np.pad(al,3),np.ones((2,2)))[3:-3,3:-3]
    al=nd.binary_opening(al,np.ones((3,1)))
    for x,y in clear:al[y*16:y*16+16,x*16:x*16+16]=0
    lb,n=nd.label(al,np.ones((3,3)));k=nd.sum(al,lb,range(1,n+1));al=np.isin(lb,1+np.nonzero(k>=60)[0])
    al[227:]=1                                              # the water line
    return A,al,no
def put(A,al,dst,src,S=None,sal=None):
    S=A if S is None else S;(x,y),(u,v)=dst,src;A[y*16:y*16+16,x*16:x*16+16]=S[v*16:v*16+16,u*16:u*16+16];al[y*16:y*16+16,x*16:x*16+16]=1 if sal is None else sal[v*16:v*16+16,u*16:u*16+16]
def solidify(al,solid):
    for x,y in solid:
        if 0<=y<15 and x*16<al.shape[1]:al[y*16:y*16+16,x*16:x*16+16]=1
FL=grab(60,88,0,130,34);BALL=grab(250,241,126,272,160)
q=np.zeros((42,42,4),np.float32);b=BALL[:42,:42];q[(42-b.shape[0])//2:(42-b.shape[0])//2+b.shape[0],(42-b.shape[1])//2:(42-b.shape[1])//2+b.shape[1]]=b;_y,_x=np.mgrid[:42,:42];_w=(q[...,0]>q[...,2]+12)|((_x<10)&(q[...,:3].sum(2)<150));q[...,3]=np.where((np.hypot(_x-20.5,_y-20.5)>17)|(_w&(_x<12)),0,q[...,3]);BALL=tidy(q)
pole=grab(160,224,125,250,192);a=np.asarray(F[160])[126:191,226:250].astype(np.float32);bb=BG[126:191,(np.arange(226,250)+int(round(P1[160]*.5)))%512];r,g,b_=a[...,0],a[...,1],a[...,2]
pm=np.abs(a-bb).sum(2)>70;pm&=~((b_>r+75)&(r<70))
xs=np.arange(24);mid=int(np.argmax((pm[20:55]).sum(0)));keep=np.zeros(pm.shape,bool);keep[:17,max(0,mid-8):mid+9]=1;keep[17:57,max(0,mid-3):mid+4]=1;keep[57:,max(0,mid-6):mid+7]=1;POLE=np.dstack([a,(pm&keep)*255.]);ys,xs=np.nonzero(POLE[...,3]);POLE=POLE[ys.min():ys.max()+1,xs.min():xs.max()+1]
def low(p,h):return np.concatenate([p[:17],p[-(h-17):]]) if h>17 else p[:h]
def creatures(a):
    H=dict(AbleToFlip=False,CanBeEaten=False,OnStomp=1,OnHitSpinJump=1,OnHitFireBall=3,OnHitIceBall=2,OnHitBoomerang=3,OnHitShell=3,OnHitObject=3,CanHurtPlayer=True)
    a.kind('IceFlame',[FL],delay=6,Behavior=3,FlyStyle=7,FlyAngle=90.0,FlySpeed=0.6,FlyDistance=40.0,HitBoxWidth=20,HitBoxHeight=20,**{**H,'OnHitFireBall':0})
    a.kind('IceFlameWall',[FL],delay=6,Behavior=3,FlyStyle=1,FlyAngle=0.0,FlySpeed=1.0,FlyDistance=0.0,HitBoxWidth=22,HitBoxHeight=24,**H)
    B=[np.rot90(BALL,-k).copy() for k in range(4)];ids=[a.art(f'SpikeBall_{i}',p) for i,p in enumerate(B)]
    for n,ang,sp,t,nx in(('SpikeBall',90.0,3.4,46.0,'SpikeBallDown'),('SpikeBallDown',270.0,3.4,46.0,'SpikeBallWait')):a.kind(n,ids,delay=4,Behavior=3,FlyStyle=1,FlyAngle=ang,FlySpeed=sp,FlyDistance=0.0,TransformCondition=2,TransformConditionValue=t,TransformID=nx,HitBoxWidth=26,HitBoxHeight=26,**H)
    a.kind('SpikeBallWait',ids,delay=4,Behavior=0,TransformCondition=2,TransformConditionValue=80.0,TransformID='SpikeBall',HitBoxWidth=26,HitBoxHeight=26,**H)
    st=[low(POLE,h) for h in(22,40,len(POLE))]
    for n,k,h,t,nx in(('IceSpike',0,18,90.0,'IceSpikeUp'),('IceSpikeUp',1,36,5.0,'IceSpikeLong'),('IceSpikeLong',2,60,70.0,'IceSpikeDown'),('IceSpikeDown',1,36,5.0,'IceSpike')):a.kind(n,[st[k]],Behavior=0,TransformCondition=2,TransformConditionValue=t,TransformID=nx,HitBoxWidth=9,HitBoxHeight=h,**H)
def objects(a,q,brick,flip,ice,coin,key,melt):
    a.tile(2,*q);a.tile(1,*brick);a.tile(152,*flip);a.tile(120,*ice);a.item(2001,*coin);a.item(2024,*key);a.tile(64,*melt)
def one():
    s=W((0,0,9,3),(0,10,14,14),(25,10,35,14),(39,13,55,14),(54,0,57,0),(60,0,65,5),(58,12,68,14),(72,14,77,14),(74,12,77,13),(76,10,77,11),(78,8,83,14),(80,6,83,7),(86,6,89,14),(96,0,102,6),(109,10,114,14),(112,4,114,9),(117,4,123,5),(117,11,123,14),(127,10,127,14))
    semi=W((15,13,24,13),(17,8,22,8),(28,7,32,7),(48,6,50,6),(51,4,59,4),(72,8,74,8),(84,8,85,8),(84,11,85,11),(83,3,86,3),(92,13,97,13),(101,13,106,13),(105,7,109,7),(115,5,116,5),(124,12,126,12))
    qb={(18,4),(21,4),(49,9),(82,3)};br={(19,4),(20,4)};fl={(87,3)};ice={(58,11),(68,11),(89,5)};co=W((18,10,21,10),(29,8,31,8))|{(59,3),(72,13),(73,13),(85,10),(115,10),(116,11),(116,13),(115,12),(125,5),(125,6)};ke={(84,10)}
    A,al,no=stage('ee/m1.npy','ee/cut1.npz',0,128,s,qb|br|fl|ice|co|ke|{(73,13),(115,12)}|W((13,3,14,5),(10,0,12,2),(13,0,15,2),(67,0,69,2),(102,0,104,2),(120,8,122,10),(90,9,90,11)))
    solidify(al,s)
    for y in range(0,3):
        for x in range(0,7):put(A,al,(x,y),(97+x%4,2+y%2))
    for y in range(10,15):put(A,al,(0,y),(1,y))
    q=(A[...,0]>190)&(A[...,1]>170)&(A[...,2]<120);al[160:192,74*16:76*16]&=~q[160:192,74*16:76*16]
    for x in range(120,128):
        for y in range(0,4):
            if (x,y) not in s:al[y*16:y*16+16,x*16:x*16+16]=0
    a=Area(A,s|{(x,-1) for x in range(128)},semi,theme='Emergency',dy=1,Time=400,MaxHP=6,InitialHP=3);a.scenery(alpha=al);objects(a,qb,br,fl,ice,co,ke,());creatures(a)
    for x,y in((9.5,10),(27,10),(43,13),(62.5,12),(71.5,8),(93.5,13),(107.5,7),(120.5,4)):a.enemy('IceSpike',x*16+8,y*16)
    for x,y in((14,3),(36.5,6),(67,3.5),(90.5,5),(103.5,3)):a.enemy('IceFlame',x*16,y*16+16)
    for x in(37.5,57,70.5):a.enemy('SpikeBallWait',x*16,276)
    a.mapobj(1003,1,9);a.obj(6018,120*16+4,11*16);a.obj(6023,122*16,11*16,PairIndex=1,StageName='Sub1');return a
def two():
    s=W((0,0,3,14),(4,0,10,2),(13,0,27,0),(13,1,23,2),(25,10,37,14),(35,8,37,9),(39,1,40,2),(38,0,46,0),(55,0,58,2),(63,9,65,14),(70,0,78,1),(76,2,78,3),(82,9,84,10),(107,4,111,14),(125,0,127,0),(132,0,141,1),(138,8,145,14),(148,7,151,9),(148,0,151,2),(155,0,157,1),(175,6,176,14),(180,0,181,5),(188,5,190,9),(200,10,207,14))
    semi=W((9,8,14,8),(16,11,22,11),(38,8,39,8),(32,2,38,2),(80,9,81,9),(112,4,113,4),(112,7,113,7),(152,8,155,8))
    ice=W((42,9,46,9),(49,7,50,7),(54,7,60,7),(61,5,61,5),(69,11,73,11),(74,10,75,10),(76,11,77,11),(85,7,87,7),(92,9,95,9),(100,7,102,7),(97,11,105,11),(116,7,118,7),(121,9,124,9),(126,9,129,9),(129,7,130,7),(134,9,137,9),(146,9,147,9),(146,13,156,13),(161,9,164,9),(159,11,161,11),(166,7,166,7),(171,9,172,9),(172,5,173,5),(184,6,185,6),(182,9,182,9),(184,10,186,10),(178,11,180,11),(196,8,197,8))
    fl={(19,7)};co=W((18,9,20,9),(51,5,53,5),(81,6,83,6),(101,6,102,6),(129,3,130,3),(152,4,154,6),(193,5,193,7))|{(74,5),(75,5),(113,6),(114,6),(178,3),(178,4)};co-={(153,5)};ke={(99,1),(153,5),(156,9),(178,5)}
    B,al,no=stage('ee/m2.npy','ee/cut2.npz',6,208,s,fl|co|ke|ice|{(112,6),(75,6),(74,6)}|W((4,3,8,13),(10,3,12,7),(94,0,99,6),(9,9,13,13),(188,10,190,13),(191,0,207,3),(196,7,207,13),(66,12,73,13),(60,12,61,13)))
    art=np.dstack([B[7*16:8*16,56*16:57*16],255.*~isbg(B[7*16:8*16,56*16:57*16].astype(int))]);solidify(al,s)
    for x,y in W((0,3,3,14)):put(B,al,(x,y),(107+x,12+y%2))
    for x,y in W((0,0,10,2)):put(B,al,(x,y),(16+x%2,0) if y==0 else (13+x%3,1+(y-1)%2))
    for x,y in W((200,10,207,14)):put(B,al,(x,y),(29+(x-200)%8,y))
    for x in range(198,208):al[227:,x*16:x*16+16]=1;B[224:,x*16:x*16+16]=B[224:,196*16-(x%4)*16:197*16-(x%4)*16]
    for x,y in W((200,10,207,14)):put(B,al,(x,y),(29+(x-200)%8,y))
    a=Area(B,s|{(x,-1) for x in range(208)},semi,theme='Emergency',name='Sub1',dy=1,AutoScroll=13,AutoScrollXSpeed=1.0,AutoScrollYSpeed=0.0,MaxHP=6);a.scenery(alpha=al);objects(a,(),(),fl,(),co,ke,ice);a.item(2040,(112,6));creatures(a)
    for k in range(7):a.enemy('IceFlameWall',-6 if k%2 else 8,k*32+34)
    for x,y in((33.5,10),(82.8,9),(109,4),(143,8),(149.5,7),(189,5)):a.enemy('IceSpike',x*16+8,y*16)
    for x,y in((50.5,3.5),(67.5,8),(95,3),(120.5,5),(134,6),(159,6),(169,5),(194,10)):a.enemy('IceFlame',x*16,y*16+16)
    for x in(48,59,79.5,90,115,131.5,168,183):a.enemy('SpikeBallWait',x*16,276)
    a.obj(6023,10*16+8,8*16,PairIndex=1,StageName='');a.obj(6032,201*16,10*16,NpcType=0,Message='This is a rebuild of Emerging Emergency, made from a video. The end of the stage was never shown.');a.obj(6029,205*16,10*16);return a,art
if __name__=='__main__':
    b,art=two();L=np.load(R+'ee/bg2.npz')['bg'].astype(np.float32);theme('Emergency',(186,194,222),layer=np.dstack([L,np.full(L.shape[:2],255.)]),ratio=.5,tiles={64:art})
    A=[one(),b];st=[(90,150),(10*16+8,8*16)];q=copy.copy(b);q.name=None;write('test','x',[q],[st[1]],out=R+'t/eeB.sfmb_map');write('Emerging Emergency (recreation)',"SanS1m0n (recreated from neoarc's 2025 showcase)",A,st)
    o=Image.new('RGB',(900,240),(120,60,120));x=0
    for p in(FL,BALL,POLE,low(POLE,22),art):i=Image.fromarray(np.asarray(p).clip(0,255).astype(np.uint8)).resize((p.shape[1]*3,p.shape[0]*3),0);o.paste(i,(x,0),i);x+=i.width+20
    o.save(R+'m3.png')
