"""Honeycomb Hustle & Buzzle, whole: builds the level from ho2.py's plan and the video's own pictures"""
from ho2 import *
import pickle
SP=pickle.load(open(Y+'spr.pkl','rb'))
def fill_unseen(M):
    """what the heads-up display always covered: the same wall two or four rows further on, for the top row the same row further left or right"""
    A=M[...,:3].copy();no=M[...,3]<=0;H,Wd=no.shape
    for d in(32,64,96):
        ys,xs=np.nonzero(no);k=(ys>=16)&(ys+d<H);k[k]&=~no[ys[k]+d,xs[k]];A[ys[k],xs[k]]=A[ys[k]+d,xs[k]];no[ys[k],xs[k]]=False
    for d in(-64,64,-128,128,-256,256):
        ys,xs=np.nonzero(no);k=(ys<16)&(xs+d>=0)&(xs+d<Wd);k[k]&=~no[ys[k],xs[k]+d];A[ys[k],xs[k]]=A[ys[k],xs[k]+d];no[ys[k],xs[k]]=False
    for d in(-32,-64):
        ys,xs=np.nonzero(no);k=xs+d>=0;A[ys[k],xs[k]]=A[ys[k],xs[k]+d];no[ys[k],xs[k]]=False
    return A,no
N0,N1=np.array([0,39,77.]),np.array([33,68,105.]);D0,D1=np.array([236,210,167.]),np.array([210,243,224.])
def skymask(A,night,tol=44):
    a,b=(N0,N1) if night else (D0,D1);v=b-a;t=np.clip(((A-a)@v)/(v@v),0,1);d=np.abs(A-(a+t[...,None]*v)).sum(2);s=d<tol
    lb,n=nd.label(~s,np.ones((3,3)));ob=nd.find_objects(lb)
    for i,o in enumerate(ob,1):                              # faint leftovers of things that flew by
        k=lb[o]==i;q=A[o][k]
        if k.sum()<9 or (k.sum()<500 and d[o][k].max()<150):s[o]|=k
    return s
def layer(night):
    if night:
        z=np.load(Y+'sky_n.npz');m=z['m'];c=(np.abs(m-N1).sum(2)<np.abs(m-N0).sum(2))&(z['n']>0);L=np.zeros((448,256,3))+N0
        for y in range(0,448,16):
            v=c[y+3:y+13].mean(0)>.5;v=np.tile(v,3);v=nd.binary_closing(v,np.ones(9));v=nd.binary_opening(v,np.ones(25));lb,n=nd.label(v)
            for a,b in((q[0].start,q[0].stop) for q in nd.find_objects(lb)):
                if not 256<=a<512:continue
                for k in range(16):
                    e=int(round(8-(64-(k-7.5)**2)**.5)) if abs(k-7.5)<8 else 8;L[y+k,np.arange(a+e,b-e)%256]=N1
        return np.dstack([np.concatenate([L,L],1),np.full((448,512),255.)])
    L=np.zeros((448,512,3))+D0;yy,xx=np.mgrid[0:16,0:32];r=((np.maximum(abs(xx-15.5)-8,0)/8)**2+((yy-7.5)/8)**2)<=1
    for x,y in((120,24),(309,56),(468,56),(75,88),(246,120),(325,120),(434,120),(72,152),(243,184),(292,184),(280,248),(468,248),(69,280),(325,312),(442,312),(243,376),(292,376),(64,408),(325,440),(435,440)):
        c=L[y-8:y+8,x-16:x+16];c[r[:,:c.shape[1]]]=D1;c[6:10,12]=c[6:10,17]=(150,196,176)
    return np.dstack([L,np.full((448,512),255.)])
def mend(A,todo,sky,bad):
    """repaint cells one at a time: plain sky, or the cell two, four, ... rows further up or down (walls repeat every two rows), whichever fits its good neighbours"""
    h,w=A.shape[0]//16,A.shape[1]//16;todo={c for c in todo if 0<=c[0]<w and 0<=c[1]<h};bad=set(bad)|todo;left=set(todo);cell=lambda x,y:A[y*16:y*16+16,x*16:x*16+16]
    def rim(x,y):
        L=[]
        for dx,dy,mine,his in((-1,0,np.s_[:,0],np.s_[:,15]),(1,0,np.s_[:,15],np.s_[:,0]),(0,-1,np.s_[0],np.s_[15]),(0,1,np.s_[15],np.s_[0])):
            n=(x+dx,y+dy)
            if 0<=n[0]<w and 0<=n[1]<h and n not in left:L.append((mine,cell(*n)[his].copy()))
        return L
    S=np.zeros((16,16,3),np.float32)+sky
    while left:
        x,y=max(left,key=lambda c:len(rim(*c)));q=rim(x,y);C=[(0,S)]+[(abs(d)*2.5+3+(d%2)*8,cell(x,y+d).copy()) for d in range(-30,31) if d and 0<=y+d<h and (x,y+d) not in bad]+[(abs(d)*2+70,cell(x+d,y).copy()) for d in(-8,-6,-4,-2,2,4,6,8) if 0<=x+d<w and (x+d,y) not in bad]
        A[y*16:y*16+16,x*16:x*16+16]=min(C,key=lambda c:c[0]+sum(np.minimum(np.abs(c[1][m]-o).sum(1),240).mean() for m,o in q)/max(1,len(q)))[1];left.discard((x,y))
TILES={}
def gold(A,x,y,sx,sy):
    """a wall tile of the day climb"""
    if not TILES:TILES['A']=m('mA',111,26)[...,:3]
    A[y*16:y*16+16,x*16:x*16+16]=TILES['A'][sy*16:sy*16+16,sx*16:sx*16+16]
def wide(A,cols):
    """to whole pages: the wall goes on to the right"""
    w=A.shape[1]//16;o=np.zeros((A.shape[0],cols*16,3),np.float32);o[:,:w*16]=A;return o
def cells(d,extra=()):
    o=set(d['donut'])|set(d['flip'])|set(d['red'])|set(d['blue'])|{(int(x),int(y)) for x,y in d['coin']+d['pink']}|set(extra)
    for x,y in d['hive']:o|=rects((int(x*16-17)//16,int(y*16-18)//16,int(x*16+16)//16,int(y*16+20)//16))
    return o
def prepare(n,d,rows,cols,extra,night,full=32,sky_=(),puts=()):
    A,no=fill_unseen(m(n,rows,cols));out=cells(d,extra);gone=out|{(x,y) for y in range(rows) for x in range(cols) if no[y*16:y*16+16,x*16:x*16+16].mean()>.1}
    sky=N0 if night else D0
    for x,y in sky_:A[y*16:y*16+16,x*16:x*16+16]=sky
    mend(A,out-set(sky_),sky,gone-set(sky_));A[-2:]=A[-3]
    for d_,q in puts:A[d_[1]*16:d_[1]*16+16,d_[0]*16:d_[0]*16+16]=A[q[1]*16:q[1]*16+16,q[0]*16:q[0]*16+16]
    s=skymask(A,night);A[s]=sky
    B=wide(A,full);al=np.ones(B.shape[:2],np.float32);al[:,:cols*16][s]=0;solid=set(d['solid'])
    if full>cols:                                            # beyond the picture: solid comb, the same as the walls
        src=[(x,y) for x,y in((0,31),(1,31),(0,32),(1,32))] if n!='mB' else [(94,1),(95,1),(94,2),(95,2)]
        for x in range(cols,full):
            for y in range(rows):q=src[(x%2)+2*(y%2)] if y else (cols-2-(x%2),0);B[y*16:y*16+16,x*16:x*16+16]=A[q[1]*16:q[1]*16+16,q[0]*16:q[0]*16+16];solid.add((x,y))
        al[:,cols*16:]=1
    for x,y in solid:al[y*16:y*16+16,x*16:x*16+16]=np.maximum(al[y*16:y*16+16,x*16:x*16+16],0)
    return B,al,solid
HIT=dict(AbleToFlip=False,CanBeEaten=False,OnHitFireBall=3,OnHitIceBall=2,OnHitBoomerang=3,OnHitShell=3,OnHitObject=3)
def kinds(a):
    a.kind('HiveBarrel',[SP['barrel0'],SP['barrel1']],delay=6,Behavior=0,HitBoxWidth=28,HitBoxHeight=40,OnStomp=2,OnHitSpinJump=2,CanHurtPlayer=False,HP=9999,**HIT)
    for n,f,w,h,dist in(('Stingby','bee',16,13,80.),('StingbyFar','bee',16,13,150.),('BigStingby','big',26,19,110.)):a.kind(n,[SP[f+'0'],SP[f+'1']],delay=4,Behavior=3,FlyStyle=7,FlyAngle=0.0,FlySpeed=.7,FlyDistance=dist,HitBoxWidth=w,HitBoxHeight=h,OnStomp=5)
    a.kind('BigStingbyStill',[SP['big0'],SP['big1']],delay=4,Behavior=0,HitBoxWidth=26,HitBoxHeight=19,OnStomp=5);a.kind('StingbyStill',[SP['bee0'],SP['bee1']],delay=4,Behavior=0,HitBoxWidth=16,HitBoxHeight=13,OnStomp=5)
    a.kind('HiveHound',[SP['hound0'],SP['hound1']],delay=8,Behavior=2,HitBoxWidth=18,HitBoxHeight=22,OnStomp=5,AbleToFlip=True,TurnAtEdge=True)
def common(a,d):
    a.tile(64,*d['donut']);a.tile(152,*d['flip']);a.tile(178,*d['red']);a.tile(183,*d['blue']);a.item(2001,*d['coin']);d['pink'] and a.item(2024,*d['pink']);kinds(a)
    for x,y in d['hive']:a.enemy('HiveBarrel',x*16,y*16+18)
def fly(a,n,*L):
    for x,y in L:a.enemy(n,x*16,y*16+8)
KW=dict(MaxHP=6,InitialHP=3,AbilityFlag=0x12b3)
def day():
    B,al,s=prepare('mA',A_,111,26,rects((5,3,6,4),(2,12,2,12),(23,3,23,3),(18,53,18,53),(23,97,23,97),(17,61,18,62),(14,73,15,74),(0,107,1,108),(21,66,22,68),(2,21,2,21),(5,21,5,21),(23,95,23,98)),False,sky_=rects((5,1,6,4),(2,12,2,12),(23,3,23,3),(21,66,22,68),(17,61,18,62),(14,73,15,74),(17,1,23,2)),puts=[((5,1),(10,1)),((22,1),(10,1))])
    a=Area(B,s,A_['semi'],theme='Honeycomb',dy=1,pages=2,vpages=7,Time=999,**KW);a.scenery(alpha=al);common(a,A_);a.item(2002,(2,12));a.item(2034,(20,97))
    c=dict(Color=1);a.mapobj(1001,1,107,Direction=3,Length=2,**c);a.mapobj(1001,14,73,Direction=2,Length=2,PipeType=2,ExitIndex=2,**c);a.mapobj(1001,17,61,Direction=4,Length=2,UseAsExitIndex=2,**c);a.mapobj(1003,3,108);a.mapobj(1011,26,100)
    a.obj(6062,5*16+8,5*16);a.obj(6023,22*16,69*16,PairIndex=1,Locked=True,StageName='Sub1');a.obj(6018,18*16+8,49*16)
    fly(a,'Stingby',(20,103.4),(12,106.9),(22,41),(6.4,41));fly(a,'StingbyFar',(20,45.4),);return a
def middle():
    B,al,s=prepare('mB',B_,15,128,rects((6,4,6,4),(8,9,9,10),(11,11,12,12),(38,10,38,11),(61,12,61,12),(89,2,90,3),(121,7,121,8),(127,5,127,5),(123,1,123,3),(86,12,87,12),(32,8,34,8),(66,11,68,12),(10,9,10,10),(7,9,7,10),(118,5,121,5),(59,12,60,12)),False,full=144,sky_=rects((61,12,61,12),(8,9,9,10),(89,2,90,3),(127,5,127,5),(80,5,82,7),(99,5,101,7),(28,5,29,7),(114,3,115,4),(119,1,122,3),(124,1,127,3)))
    a=Area(B,s,B_['semi'],theme='Honeycomb',name='Sub1',dy=1,pages=9,**KW);a.scenery(alpha=al);common(a,B_);a.item(2047,(61,12));a.item(2037,(90,2));a.item(2034,(38,11))
    a.mapobj(1001,115,3,Direction=3,Length=2,PipeType=4,StageName='Sub2',ExitIndex=1,Color=3);a.mapobj(1011,128,5);a.obj(6062,6*16,5*16);a.obj(6023,2*16,13*16,PairIndex=1,StageName='');a.obj(6018,11*16+8,13*16);a.obj(6018,121*16+8,9*16)
    for x,y in((34,9),(38,5),(44,9),(58,5),(71,9),(67,13),(67,5),(87,9),(88,13),(92,13)):a.enemy('HiveHound',x*16,y*16)
    return a
def night():
    B,al,s=prepare('mC',C_,79,26,rects((1,4,2,4),(10,4,12,4),(22,26,22,26),(18,53,23,53),(18,49,18,49),(13,11,14,11),(12,47,13,47),(12,33,14,34),(21,33,23,33),(21,34,21,34),(19,41,21,42),(18,74,19,76),(22,75,23,76),(13,65,13,65),(17,49,19,49),(12,30,13,31)),True,puts=[((10,4),(18,4)),((20,74),(20,72)),((20,75),(20,71)),((20,76),(20,72))],sky_=rects((12,4,12,5),(18,49,19,49),(13,11,14,11),(12,47,13,47),(12,33,14,34),(21,33,23,33),(19,41,21,42),(18,74,20,76),(12,30,13,31),(3,9,3,12),(3,68,5,71),(3,48,5,51),(20,16,23,19),(20,40,23,43),(18,53,23,53),(22,26,22,26),(1,10,1,10)))
    a=Area(B,s,C_['semi'],theme='HoneycombNight',name='Sub2',dy=1,pages=2,vpages=5,env=0,**KW);a.scenery(alpha=al);common(a,C_);a.item(2025,(20,52),(12,47),(22,26));a.item(2039,(1,10))
    a.mapobj(1001,22,75,Direction=2,Length=2,UseAsExitIndex=1,Color=3);a.mapobj(1011,26,70);a.obj(6062,2*16,5*16);a.obj(6023,19*16,77*16,PairIndex=2,Locked=True,StageName='Sub3')
    fly(a,'Stingby',(20,69),(11,69),(16,7.4),(10,23));fly(a,'StingbyFar',(10,35.4),(16,73.4));fly(a,'BigStingby',(8,75.2),(13,43.1),(5.2,18),(4.6,43.1));return a
def last():
    F=np.load(Y+'b.npy',mmap_mode='r');E=np.median(np.asarray(F[752:783]).astype(np.float32),0);k=np.ones((240,416),np.float32);k[8:46,10:64]=0;k[10:44,193:224]=0;k[8:56,288:404]=0
    E,no=fill_unseen(np.dstack([E,k]));Q=m('mD',15,48);Q[:,755:]=0;M,nn=fill_unseen(Q);W_=112;A=np.zeros((240,W_*16,3),np.float32);A[:,:416]=E
    for x,y in rects((3,11,4,12),(9,11,10,12),(15,11,16,12),(21,11,22,12),(2,2,4,6),(9,2,10,6),(15,1,16,6),(21,1,22,6)):A[y*16:y*16+16,x*16:x*16+16]=N0
    for x in(*range(5,9),*range(17,21),2,11,14,23):
        b=x not in(2,11,14,23)
        for y in range(1,7 if b else 4):
            q=(9 if y%2 else 8) if b else 10;A[y*16:y*16+16,x*16:x*16+16]=A[q*16:q*16+16,x*16:x*16+16]
    A[9*16:10*16,14*16:15*16]=A[11*16:12*16,14*16:15*16]
    for x in range(26):gold(A,x,0,*((3,0) if x in(1,13) else (24,0) if x in(12,24) else (5,31) if x in(0,25) else (8+x%4,0)))
    for y in range(1,5):gold(A,1,y,1,y+16);gold(A,13,y,1,y+16);gold(A,12,y,24,4+y);gold(A,24,y,24,4+y);gold(A,0,y,4,30+y%2);gold(A,25,y,5,30+y%2)
    out=rects((11,10,12,11),(24,11,25,11),(34,11,35,11),(36,1,40,10),(5,3,5,3),(12,3,12,3),(8,8,8,8),(14,9,14,9),(6,9,6,9),(39,0,47,3));txt=M[64:160,640:768].copy();sk=rects((11,10,12,11),(24,11,25,11),(34,11,35,11),(36,2,40,10),(39,1,47,3),(12,3,12,3),(8,8,8,8),(14,9,14,9),(6,9,6,9),(5,3,5,3),(4,1,4,3));mend(M,rects((36,1,38,1)),N0,out|sk);
    for x,y in sk:M[y*16:y*16+16,x*16:x*16+16]=N0
    for x in range(39,48):M[:16,x*16:x*16+16]=M[:16,(x-16)*16:(x-15)*16]
    txt[:,112:]=N0
    for y_,g_ in enumerate(('##.##.','.###.#','.##...','.##...','####..')):
        for x_,c_ in enumerate(g_):
            if c_=='#':txt[34+y_,112+x_]=(255,255,255)
    #                                           # the picture ends in the middle of 'under' and 'the': finish the letters
    M[64:160,640:768]=txt
    sol=rects((0,0,25,0),(0,1,1,14),(12,1,13,14),(24,1,25,14),(2,13,11,14),(14,13,23,14));A[:,48*16:96*16]=M
    s1=skymask(A[:,:416],True);s2=skymask(A[:,48*16:96*16],True);s2[64:160,640:768]=np.minimum(np.abs(M[64:160,640:768]-N0).sum(2),np.abs(M[64:160,640:768]-N1).sum(2))<15;al=np.ones(A.shape[:2],np.float32);al[:,:416][s1]=0;al[:,48*16:96*16][s2]=0;A[al==0]=N0
    for x in(*range(26,48),*range(96,W_)):
        for y in range(15):
            if x>=96 and x<W_-2 and 1<=y<11:al[y*16:y*16+16,x*16:x*16+16]=0;A[y*16:y*16+16,x*16:x*16+16]=N0;continue
            if not(y==0 or (y==11 and 96<=x<W_-2)):gold(A,x,y,4+x%2,30+y%2);continue
            q=(80+x%4,y);A[y*16:y*16+16,x*16:x*16+16]=A[q[1]*16:q[1]*16+16,q[0]*16:q[0]*16+16]
    sol|=rects((26,0,47,14),(48,0,W_-1,0),(48,13,55,14),(56,12,63,14),(64,11,71,14),(84,11,W_-1,14),(W_-2,1,W_-1,14))
    al[:,47*16:48*16]=1;a=Area(A,sol,set(),theme='HoneycombNight',name='Sub3',dy=1,pages=7,**KW);a.scenery(alpha=al);kinds(a);a.tile(64,*rects((72,11,73,11),(82,11,83,11)))
    for x,y in((74.5,13.3),(79.5,8)):a.enemy('HiveBarrel',x*16,y*16+18)
    a.item(2001,(79,6),(80,6));dr=lambda x,y,p,**k:a.obj(6023,x*16,y*16,PairIndex=p,StageName=k.pop('StageName',''),**k)
    dr(4,13,2);dr(10,13,3,Locked=True);dr(16,13,3);dr(22,13,4,Locked=True);dr(50,13,4);dr(60,12,5,StageName='Sub4');a.obj(6029,86*16+8,11*16);a.enemy('BigStingbyStill',7*16,5*16);a.enemy('StingbyStill',19*16,5*16);return a
def bonus():
    F=np.load(Y+'b.npy',mmap_mode='r');A=np.median(np.asarray(F[844:914]).astype(np.float32),0);k=np.ones((240,416),np.float32);k[8:46,10:64]=0;k[10:46,192:226]=0;k[8:37,288:406]=0;k[8:55,346:406]=0;ref=A.copy()
    ys,xs=np.nonzero(k==0);A[ys,xs]=D0;mint=(ref[...,1]>ref[...,0]+8)&(k>0)
    for x in range(288,406):                                   # the pale hill behind the clock goes on up as far as it does beside it
        top=min((y for y in range(58,120) if mint[y,x]),default=200)
        if top<=60:A[int(58-(x-330)*.42) if x>330 else 58:58,x]=D1
    for x0,y0,x1,y1 in((22,124,58,152),(354,92,404,124),(194,174,250,208)):A[y0:y1,x0:x1]=D1
    B=wide(A,32)
    for x in range(26,32):B[:,x*16:x*16+16]=A[:,395:396];B[208:,x*16:x*16+16]=A[208:,(x-8)*16:(x-7)*16]
    a=Area(B,rects((0,13,31,14),(26,0,31,12)),set(),theme='HoneycombBonus',name='Sub4',dy=1,pages=2,**KW);a.scenery();kinds(a);a.mapobj(1011,26,8);a.obj(6023,13*16,13*16,PairIndex=5,StageName='')
    a.enemy('StingbyStill',2.5*16,9*16);a.enemy('BigStingbyStill',23.6*16,7.4*16);return a
if __name__=='__main__':
    PX.update(Honeycomb=dict(colours=56,near=2.6,sharp=.25),HoneycombNight=dict(colours=64,near=2.6,sharp=.25),HoneycombBonus=dict(colours=64,near=1.5,sharp=.2))
    theme('Honeycomb',tuple(int(v) for v in D0),layer=layer(False),ratio=.5,drift=-.1);theme('HoneycombNight',tuple(int(v) for v in N0),layer=layer(True),ratio=.5,drift=-.1);theme('HoneycombBonus',tuple(int(v) for v in D1))
    L=[day(),middle(),night(),last(),bonus()];import pack;pack.make('Honeycomb',L[:3],'Honeycomb',[pack.far('Honeycomb','Honeycomb',-.1)],D0);pack.make('HoneycombNight',L[:3],'Honeycomb Night',[pack.far('HoneycombNight','HoneycombNight',-.1)],N0);write('Honeycomb Hustle & Buzzle (recreation)',"TheLBcats (recreated from the author's own video)",L,[(3*16+8,109*16)]+[(3*16,13*16)]*4)
