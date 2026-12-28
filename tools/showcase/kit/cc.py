"""Caliente Cavern: two lava halls and a dark cave, joined by pipes"""
import sys,copy;sys.path.insert(0,'C:/mvr_video/work/kit')
from cc_art import *
import cc_back
W=rects
def trim(p,m):
    """each row starts and ends at the bright orange rim: bits of coins, pipes and wall outside it go"""
    r,g,b=p[...,0],p[...,1],p[...,2];o=(r>205)&(g>75)&(g<165)&(b<75)&m;o=nd.binary_opening(o,np.ones((2,1)));m=m.copy()
    for y in range(8,len(m)):
        x=np.nonzero(o[y])[0]
        if len(x) and x[0]<20:m[y,:x[0]]=0
        if len(x) and x[-1]>32:m[y,x[-1]+1:]=0
    return m
def col(P,i,c):
    p=column(P,i,c,74,214);m=p[...,3]>0;yy,xx=np.mgrid[-9:10,-9:10];m2=nd.binary_opening(np.pad(m,((12,12),(0,0)),mode='edge'),yy**2+xx**2<=81)[12:-12];m2=nd.binary_dilation(m2)&m;m2=trim(p,m2);ys=np.nonzero(m2.any(1))[0];p=p[ys[0]:-6].copy();p[...,3]=m2[ys[0]:-6]*255.
    body=p[-48:].copy();q=np.concatenate([p,body[::-1][:24],body[-24:]]);h=170
    return np.concatenate([q[:h],np.zeros((max(0,h-len(q)),q.shape[1],4),np.float32)+0])[:h] if len(q)<h else q[:h]
COLS=[col(PB,i,24) for i in(434,435,494,527,528)]
A,na=load('cc/A.npz',5,0,160,15);B,nb=load('cc/B.npz',5,0,48,15);D,nd_=load('cc/D.npz',5,0,96,31)
def unseen(no):h,w=no.shape[0]//16,no.shape[1]//16;return {(x,y) for y in range(h) for x in range(w) if no[y*16:y*16+16,x*16:x*16+16].mean()>.03}
def lavafill(M,cells):
    for x,y in cells:
        M[y*16:y*16+16,x*16:x*16+16]=(178,28,12)
        if (x,y-1) not in cells:M[y*16:y*16+16,x*16:x*16+16]=TOP
TOP=A[13*16:14*16,16*16:17*16].copy()
def skull():
    out=[]
    for i,x0,x1,y0 in((488,25,44,10),(486,19,38,11)):
        px=5+24*16-PB[i][0];a=np.asarray(F[i])[84+y0:84+28,px+x0:px+x1].astype(np.float32);d=np.abs(a-np.array([80,32,20.])).sum(2)>58;d&=~((a[...,0]>150)&(a[...,1]<140)&(a[...,2]<70))
        d=nd.binary_closing(np.pad(d,4),np.ones((4,4)))[4:-4,4:-4];d=nd.binary_fill_holes(d);lb,n=nd.label(d,np.ones((3,3)));k=nd.sum(d,lb,range(1,n+1));d=lb==1+int(np.argmax(k));ys,xs=np.nonzero(d);out.append(np.dstack([a,d*255.])[ys.min():ys.max()+1,xs.min():xs.max()+1])
    return out
SK=skull()
def common(a,cols,skulls,surf,rise=128.):
    """lava columns: bubble 54 ticks, up 40, sway 150, down 64; as measured: hall 1 pairs a quarter cycle apart, hall 2 all together"""
    k=dict(AbleToFlip=False,CanBeEaten=False,OnStomp=1,OnHitSpinJump=1,OnHitFireBall=3,OnHitIceBall=2,OnHitBoomerang=3,OnHitShell=3,OnHitObject=3,CanHurtPlayer=True,HitBoxWidth=34,HitBoxHeight=160,TransformCondition=2)
    ids=[a.art(f'LavaColumn_{i}',tidy(p)) for i,p in enumerate(COLS)]
    a.kind('LavaWait',ids,delay=9,Behavior=0,TransformConditionValue=54.0,TransformID='LavaUp',**k);a.kind('LavaUp',ids,delay=9,Behavior=3,FlyStyle=1,FlyAngle=90.0,FlySpeed=rise/40,FlyDistance=0.0,TransformConditionValue=40.0,TransformID='LavaColumn',**k)
    a.kind('LavaColumn',ids,delay=9,Behavior=0,TransformConditionValue=150.0,TransformID='LavaDown',**k);a.kind('LavaDown',ids,delay=9,Behavior=3,FlyStyle=1,FlyAngle=270.0,FlySpeed=rise/64,FlyDistance=0.0,TransformConditionValue=64.0,TransformID='LavaWait',**k)
    for x,up in cols:a.enemy('LavaUp' if up else 'LavaWait',x*16,surf*16+36+rise)
    a.kind('BonyGoomba',SK[:2],delay=10,Behavior=2,WalkStyle=1,WalkSpeed=0.5,HitBoxWidth=14,HitBoxHeight=15,OnStomp=3)
    for x,y in skulls:a.enemy('BonyGoomba',x*16+8,y*16)
# ---- hall 1
sA=W((0,0,43,2),(0,3,3,3),(10,3,15,3),(28,3,33,3),(40,3,43,3),(54,0,57,3),(58,0,65,2),(66,0,69,5),(86,0,89,5),(90,0,97,2),(98,0,101,3),(130,0,133,5),(146,0,149,5),(158,0,159,14),(0,10,3,14),(4,12,7,14),(18,12,25,14),(36,12,39,14),(40,10,43,14),(54,8,57,14),(66,10,69,14),(86,10,89,14),(98,8,101,14),(118,4,121,14),(122,12,129,14),(130,10,133,14),(138,6,141,14),(146,10,149,14),(150,12,157,14))
semA=W((8,12,17,12),(26,12,35,12),(44,10,53,10),(58,12,65,12),(70,10,85,10),(77,6,78,6),(90,12,97,12),(102,8,117,8),(108,4,117,4),(109,10,110,10),(122,4,124,4),(134,10,137,10),(142,10,145,10),(154,6,157,6),(4,11,5,11),(38,11,39,11),(58,8,59,8),(64,11,65,11),(90,11,91,11),(96,8,97,8),(122,11,125,11),(150,11,153,11),(128,3,129,3),(150,3,151,3))
lavA=W((8,13,17,14),(26,13,35,14),(44,13,53,14),(58,13,65,14),(70,13,85,14),(90,13,97,14),(102,13,117,14),(134,13,137,14),(142,13,145,14))
colA=[(13,0),(31,0),(49,0),(75,1),(81,0),(107,1),(113,0),(136,1),(144,0)]
coinA=[(12,6),(13,6),(30,6),(31,6),(48,6),(49,6),(47,7),(50,7),(73,7),(74,6),(75,6),(76,7),(79,7),(80,6),(81,6),(82,7),(109,2),(110,2),(147,8),(148,8),(155,4),(156,4)]
def clean(M,no,cols,top,surf,coins,extra,solid,lava,far=(),semi=()):
    """take the smeared lava columns, coins and enemies out of the scenery"""
    c=set(coins)|set(extra)|(unseen(no)-set(lava))
    for x,_ in cols:c|=W((int(x*16-30)//16,top,int(x*16+29)//16,surf-1))
    heal(M,c-set(lava),bad=set(lava)|set(far));ledges(M,semi,c);lavafill(M,lava)
HA=[(11,6,14,11),(29,6,32,11),(46,4,51,9),(72,4,76,9),(79,4,83,9),(77,4,78,5),(104,4,107,7),(112,5,115,7),(135,4,137,9),(142,4,143,9),(138,4,141,5)]
HB=[(16,1,19,6),(24,1,27,6),(20,1,23,3),(16,8,17,9),(26,8,27,9)]
def hallA():
    drip=A[64:96,29*16:33*16].copy()
    blk=W((20,8,23,8));br=W((122,8,124,8));big=W((115,5,117,6),(150,1,152,2))-{(150,3)};pipe=W((156,10,157,11))
    clean(A,na,colA,5,13,coinA,blk|br|big|pipe,sA,lavA,semi=semA);cc_back.paint(A,HA)
    for x in(11,29):A[64:96,x*16:x*16+64]=drip
    a=Area(A,sA|{(x,-1) for x in range(160)},semA,theme='Caliente',dy=1,Time=500,MaxHP=6,InitialHP=3,AbilityFlag=0x12b3);a.scenery();a.tile(152,*blk);a.tile(1,*br);[a.tile(99 if (x,y-1) in lavA else 83,(x,y)) for x,y in lavA];a.item(2001,*coinA);a.item(2039,(116,5));a.item(2037,(151,1))
    common(a,colA,[(56,8),(38,12),(111,4),(131,10),(99,8)],13);a.mapobj(1003,1,9);a.mapobj(1001,156,10,Direction=2,Length=2,PipeType=4,StageName='Sub1',ExitIndex=1);return a
# ---- hall 2
sB=W((0,0,1,14),(2,0,9,2),(10,0,13,5),(10,10,13,14),(2,12,9,14),(30,0,33,5),(30,10,33,14),(34,0,41,2),(34,12,41,14),(42,0,47,14));semB=W((14,10,17,10),(26,10,29,10),(18,7,25,7),(20,4,23,4),(21,12,22,12),(6,11,9,11),(34,11,37,11));lavB=W((14,13,29,14));colB=[(16.1,0),(20.1,0),(24.1,0),(28.1,0)]
coinB=[(21,5),(22,5),(31,8),(32,8),(12,8)]
def hallB():
    for y in range(15):
        for x in range(44,48):B[y*16:y*16+16,x*16:x*16+16]=B[y*16:y*16+16,43*16:44*16] if y>2 else B[7*16+(y*16):8*16+y*16,43*16:44*16]
    led=[B[4*16:5*16,q*16:q*16+16].copy() for q in(20,21,22,23)];sign=B[142:194,337:367].copy()
    clean(B,nb,colB,6,13,coinB,W((21,1,24,3),(19,0,20,2),(2,10,3,11),(40,10,41,11),(25,6,26,6)),sB,lavB,far=W((20,8,23,12)))
    cc_back.paint(B,HB);B[142:194,337:367]=sign
    for x0,x1,y in((14,17,10),(26,29,10),(18,25,7),(21,22,12)):
        for x in range(x0,x1+1):B[y*16:y*16+16,x*16:x*16+16]=led[0 if x==x0 and x>14 else 3 if x==x1 and x<29 else 1+x%2]
    a=Area(B,sB|{(x,-1) for x in range(48)},semB,theme='Caliente',name='Sub1',dy=1,pages=3,MaxHP=6,InitialHP=3,AbilityFlag=0x12b3);a.scenery();[a.tile(99 if (x,y-1) in lavB else 83,(x,y)) for x,y in lavB];a.item(2001,*coinB)
    common(a,colB,[(24,7),(11,10)],13);a.obj(6018,22*16+4,4*16);a.mapobj(1001,3,10,Direction=5,Length=2,UseAsExitIndex=1);a.mapobj(1001,40,10,Direction=2,Length=2,PipeType=4,StageName='Sub2',ExitIndex=1);return a
# ---- the dark cave
sD=W((0,0,3,11),(0,12,1,30),(2,12,13,15),(4,0,31,3),(48,0,73,3),(6,21,13,24),(10,20,13,30),(2,29,13,30),(24,8,31,11),(24,20,31,30),(28,12,31,30),(48,8,55,11),(48,12,51,30),(52,20,55,30),(66,4,73,7),(66,8,69,11),(66,12,73,15),(66,20,95,30),(34,9,36,11),(43,9,45,11),(74,0,95,3))
semD=W((14,20,23,20),(2,25,3,25),(4,21,5,21),(14,12,16,12),(21,8,23,8),(21,16,23,16),(26,12,27,12),(13,10,13,10),(24,18,24,18),(52,12,53,12),(55,18,55,18),(56,8,58,8),(56,16,58,16),(56,20,65,20),(63,12,65,12),(70,8,71,8))
lavD=W((14,21,23,30),(32,12,47,30),(56,21,65,30));colD=[(19,0),(40.1,1),(61,0)];coinD=[(53,6),(54,6),(67,18),(68,18),(39,4),(40,4),(38,5),(41,5)]
def cave():
    m,_=cellstat(D);un=unseen(nd_)
    # brightness: well lit where the light passed, dim elsewhere: even it out with the lit value of its neighbourhood
    l=D.sum(2);h,w=l.shape;g=nd.gaussian_filter(np.where(l>5,l,0),14)/np.maximum(nd.gaussian_filter((l>5)*1.,14),.05);want=165.;lavmask=np.zeros((h,w),bool)
    for x,y in lavD:lavmask[y*16:y*16+16,x*16:x*16+16]=1
    k=np.clip(want/np.maximum(g,30),.6,2.0);D[~lavmask]*=k[~lavmask][:,None]
    SRC=D.copy()
    for y in range(4,31):
        for x in range(66 if y>=22 else 74,96):
            if y>=20:sx,sy=(67+(x-66)%6 if y==20 else 68+(x-66)%4),(20 if y==20 else 24+y%2)
            else:sx,sy=66+(x-74)%2,17
            D[y*16:y*16+16,x*16:x*16+16]=SRC[sy*16:sy*16+16,sx*16:sx*16+16]
    nd_[:,74*16:]=0
    top={(x,y) for x in range(74,96) for y in range(4)}
    clean(D,nd_,[(19,0),(40.1,1)],5,12,coinD,W((6,8,9,8),(15,8,15,8),(64,8,64,8),(27,16,27,16),(8,27,9,28),(70,11,70,11),(65,19,65,19),(59,14,62,19),(18,12,20,19))|top,sD,lavD,far=W((34,8,36,11),(43,8,45,11),(66,17,73,19),(6,17,9,20)),semi=semD)
    for c0 in(18,60):
        for y in range(10 if c0==18 else 14,20):D[y*16:y*16+16,c0*16:c0*16+48]=SRC[(9+(y-9)%5)*16:(10+(y-9)%5)*16,60*16:63*16]
    a=Area(D,sD|{(x,-1) for x in range(96)},semD,theme='Caliente',name='Sub2',env=6,dy=1,pages=6,MaxHP=6,InitialHP=3,AbilityFlag=0x12b3);a.scenery();a.tile(152,*W((6,8,9,8),(15,8,15,8),(64,8,64,8)));a.tile(1,(27,16),(37,9),(42,9),(17,14),(18,14));[a.tile(99 if (x,y-1) in lavD else 83,(x,y)) for x,y in lavD];a.item(2001,*coinD);a.item(2047,(70,11))
    common(a,[],[(12,20),(10,12),(52,8),(65,20)],21);[a.enemy('LavaWait',x*16,s*16+36+128) for x,s in((61,21),)]
    dot=a.art('Glow',np.dstack([np.full((2,2,3),90.),np.full((2,2),255.)]))
    for x,y,r in((16,22,90),(21,22,90),(35,13,110),(40,13,110),(45,13,110),(59,22,90),(63,22,90),(19,16,70),(61,16,70),(80,18,60),(88,17,80)):a.obj(6040,x*16+8,y*16+8,PixelArtID=dot,Scale=1,IsFront=False,Brightness=r)
    a.mapobj(1001,8,27,Direction=2,Length=2,UseAsExitIndex=1);a.obj(6032,80*16,20*16,NpcType=0,Message='This is a rebuild of Caliente Cavern, made from a video. The way from here to the goal was never shown.');a.obj(6029,88*16,20*16);return a
def dict_area(q):q=copy.copy(q);q.name=None;return q
if __name__=='__main__':
    theme('Caliente',(70,34,22),tiles=pinkpipes());a=[hallA(),hallB(),cave()];[write('test','x',[dict_area(q)],[p],out=R+f't/cc{n}.sfmb_map') for q,p,n in((a[1],(90,180),'B'),(a[2],(110,450),'D'))];write('Caliente Cavern (recreation)',"TheLBcats (recreated from neoarc's 2025 showcase)",a,[(24,150),(70,180),(110,450)])
    view(D,sD,semD,out='m.png',cols=96,z=1);view(A,sA,semA,out='m2.png',cols=80,z=1)
    o=Image.new('RGB',(700,380),(40,90,60))
    for k,p in enumerate(COLS+SK):i=Image.fromarray(p.clip(0,255).astype(np.uint8)).resize((p.shape[1]*2,p.shape[0]*2),0);o.paste(i,(k*110 if k<5 else 550,0 if k<5 else (k-5)*50),i)
    o.save(R+'m3.png')
