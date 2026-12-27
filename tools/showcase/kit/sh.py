"""Shadow Puppets, from the author's own HD video. Two colours a room, so the walls and decorations come out of the video exactly, pixel for
pixel; everything that moves is the game's own object, black through the game's own Silhouette environment."""
import sys;sys.path[:0]=['C:/mvr_video/work/kit']
from kb import *
import pixel
from scipy import ndimage
pixel.clean=lambda A,**k:(A,A.shape[0]*A.shape[1]//256)
Y='C:/mvr_video/yt/lb/sp/';W=rects
KW=dict(MaxHP=6,InitialHP=3,MVRKeyCoinsAllAreas=True);RED,BLUE,SWITCH=178,183,176
def shade(n,w,h,t=.5):
    """1 = black, 2 = never seen; t: black where the light shone through less often than this"""
    f=np.load(Y+f'm{n}.npz');r,c=f['r'],f['c'];S=np.ones((h*16,w*16),np.float32);k=c>0;H,B=min(r.shape[0],h*16),min(r.shape[1],w*16);S[:H,:B]=np.where(k[:H,:B],r[:H,:B]<t,2);S[S==1]=1;S[H:]=2;return S
def put(S,cells,v):
    for x,y in cells:S[y*16:y*16+16,x*16:x*16+16]=v
def area(n,S,opened,theme,name=None,up=0,semi=(),clear=(),black=(),light=(),vp=2,**kw):
    """opened: cells Mario can be in (rows of the video's map); clear: cells whose picture goes, an object stands there"""
    h,w=S.shape[0]//16,S.shape[1]//16;put(S,clear,0);put(S,black,1)
    U=S>1;op=np.zeros(S.shape,bool)
    for x,y in opened:op[y*16:y*16+16,x*16:x*16+16]=1
    S[U&~op]=1;I=ndimage.distance_transform_edt(U,return_distances=False,return_indices=True);S=np.where(U&op,np.where(U,0,S)[tuple(I)],S)      # never seen, but open: as the nearest place that was
    lab,n=ndimage.label(S<.5)                                                      # slivers of light in the walls: left from the video's edges
    for i,sl in enumerate(ndimage.find_objects(lab)):
        m=lab[sl]==i+1
        if (min(m.shape)<4 or m.sum()<30) and not op[sl][m].any():S[sl][m]=1
    for x0,y0,x1,y1,v in light:S[y0:y1,x0:x1]=v
    S=S[up*16:];H=vp*16-1;S=np.concatenate([S,np.ones((max(0,H*16-S.shape[0]),S.shape[1]),np.float32)])[:H*16]
    solid={(x,y) for x in range(w) for y in range(H)}-{(x,y-up) for x,y in opened}
    a=Area(np.zeros((H*16,w*16,3),np.float32),solid,semi={(x,y-up) for x,y in semi},theme=theme,name=name,env=4,dy=1,pages=w//16,vpages=vp,**kw);a.scenery(alpha=S);a.up=up;return a
def O(a,t,x,y,**k):a.obj(t,x*16,(y-a.up)*16,**k)                     # x: middle, y: bottom, in tiles of the video's map
def E(a,t,x,y,**k):a.enemy(t,x*16,(y-a.up)*16,**k)
def grey():
    S=shade('1',112,32);op=set()
    # start room
    op|=W((1,28,5,28),(1,25,11,27),(3,23,8,24),(9,24,10,24),(5,20,8,22),(5,20,13,21),(7,18,10,19),(9,16,13,17),(14,17,20,18),(12,26,20,27),(13,22,14,23),(15,22,16,27),(17,22,20,27))-W((9,22,12,23),(11,24,15,25))
    op|=W((20,22,25,25),(21,19,25,21),(21,16,33,18))-W((20,28,20,28))
    # switch room and what it opens
    op|=W((29,24,33,28),(31,19,35,21),(34,16,36,19),(31,22,31,23),(36,20,36,21),(37,20,38,23),(39,22,45,25),(41,16,43,21),(37,16,40,17),(34,26,40,27),(46,22,50,30),(48,20,50,21),(49,18,58,18),(49,19,51,19))-W((36,18,36,19))
    # skewer rooms
    op|=W((59,15,75,18),(61,19,65,22),(55,23,65,30),(66,24,70,27),(71,22,75,28),(76,23,78,26),(79,23,81,26),(82,20,82,25),(81,21,83,22),(83,18,87,21),(83,23,83,23),(82,19,84,21))
    # the three lifts
    op|=W((88,18,103,30),(95,17,96,17),(100,12,101,17),(101,10,102,13))
    # chain ball room, back to the mushroom
    op|=W((101,4,103,9),(103,3,103,3),(100,6,103,9),(95,7,99,9),(89,4,94,12),(90,3,93,3),(90,13,93,13),(85,7,88,9),(80,3,80,9),(80,4,82,9),(83,6,83,9),(84,7,84,9),(76,8,84,9),(54,3,77,7),(59,8,61,8),(71,8,73,8),(54,8,56,9))-W((91,8,92,8))
    blocks=W((36,20,36,21),(36,26,36,27),(46,26,50,27),(61,20,65,21));reds=W((31,22,31,23),(44,22,45,25),(37,16,40,17),(68,24,68,27),(76,23,77,26))
    don=W((41,20,43,20),(101,10,102,10),(100,14,101,14));coins=[(22,24),(23,24),(24,24),(40,24),(41,24),(42,24),(47,24),(48,24),(49,24),(62,19),(63,19),(64,19),(90,21),(91,21),(100,21),(101,21)];moons=[(23,22),(42,18),(59,28),(88,28),(102,5)]
    clear=blocks|reds|don|set(coins)|set(moons)|{(31,25)}|W((9,19,9,20))|W((39,17,40,17))
    L=[(88*16,23*16,94*16,24*16,0),(99*16,23*16,104*16,24*16,0),(95*16,17*16,97*16,26*16-16,0),(95*16+10,20*16,96*16+10,22*16,0)]+[(int(x*16)+1,18*16,int(x*16)+7,30*16-2,1) for x in(89.35,92.35,94.35,97.35,99.35,102.35)]
    # what hid part of the drawing: skewers, saws, Mario
    q=S.copy();q0=shade('1',112,32,.3)
    for x0,y0,x1,y1 in((26,17,28,19),(100,15,102,18),(58,27,60,28)):q[y0*16:y1*16,x0*16:x1*16]=0
    S=q;D=shade('1',112,32,.05)                                                  # behind the skewers only what is black all the time is drawing
    for x0,y0,x1,y1 in((59,15,69.3,19),(71,24.7,76,29)):k=np.s_[int(y0*16):int(y1*16),int(x0*16):int(x1*16)];S[k]=D[k]
    k=np.s_[int(25.7*16):27*16,73*16:76*16];S[k]=q0[k];k=np.s_[18*16:19*16,61*16:66*16];S[k]=q0[k]
    S[18*16:int(18.6*16),72*16:76*16]=0
    S[int(15.3*16):int(18.4*16),int(69.3*16):76*16]=0;S[22*16:int(24.7*16),71*16+4:76*16]=0
    for x,y in((7,22.8),(48.6,30),(58.5,24.9),(56.5,29.9),(68,16.7),(91,28.9),(96,27.8),(101,26.7)):
        yy,xx=np.mgrid[:S.shape[0],:S.shape[1]];S[(xx-x*16)**2+(yy-y*16)**2<25**2]=0
    for x,y0,y1 in((6.3,20,24),(7.3,18,24),(56.3,23,28.6),(58.3,23,24)):S[int(y0*16):int(y1*16),int(x*16)+1:int(x*16)+7]=1       # the ropes behind the saws
    a=area('1',S,op,'ShadowGrey',semi=W((21,19,25,19),(47,22,50,22),(55,29,65,29),(93,25,98,25)),clear=clear-{(95,17)},light=L,MVRClearCondition=[dict(Type='DefeatType',Target=1,Object=3042)],**KW)
    a.solid-=W((55,29,65,29));a.tile(BLUE,*blocks);a.tile(RED,*reds);a.tile(64,*don);a.tile(SWITCH,(31,25),(58,16),(58,17));a.tile(1,(91,4),(92,4))
    a.item(2001,*coins);a.item(2024,*moons);a.item(2037,(9,20))
    for x,y in((7,24.3),(48.5,31.5),(58.5,26.4),(56.5,31.4),(68,18.2),(91,30.4),(96,29.3),(101,28.2)):E(a,3048,x,y)
    E(a,3045,76,18.75,Direction=1,Length=17);E(a,3045,73.5,23,Direction=0,Length=5)
    E(a,3024,59,29,Direction=3);E(a,3024,96,19)
    O(a,6003,90.5,23.5,BridgeType=11,Length=5);O(a,6003,101.5,23.5,BridgeType=13,Length=5)
    E(a,3056,92,9,Length=5,Speed=1.,InitialAngle=20)
    for x in(60.5,66.5,72.5):E(a,3056,x,2.5,Length=5,Speed=1.,InitialAngle=150,MoveMode=1)
    a.item(2002,(55,9));O(a,6035,55,9,GenerateType=1,Interval=8,MaxCount=1)
    a.mapobj(1001,91,1,Direction=4,Length=3,PipeType=4,StageName='Sub1',ExitIndex=1);a.mapobj(1011,105,16);return a
def blue():
    S=shade('2',80,32);T=shade('2b',34,17);S[18*16:30*16,1*16:26*16]=T[3*16:15*16,1*16:26*16]                # the start of the room again, with the moons gone
    op=W((3,2,24,13),(3,18,7,27),(1,24,2,26),(6,28,7,29),(8,20,14,26),(13,18,14,19),(15,20,19,25),(16,26,18,27),(16,28,19,29),(20,11,21,27),(22,20,26,21),(22,20,24,24),(27,17,46,21),(29,22,46,25),(29,27,46,27),(44,14,46,16))
    op-=W((8,1,12,5),(18,6,22,10));op|=W((29,2,51,4),(29,5,29,12),(30,6,30,12),(43,5,45,7),(42,6,46,13),(31,10,41,12),(33,6,39,8),(36,9,36,9),(50,2,51,13),(52,12,53,13),(54,2,77,13),(56,14,58,14))-W((59,4,63,14),(73,5,75,10),(46,5,49,5),(47,5,49,13))
    don=W((3,6,7,6),(13,6,17,6),(23,6,24,6),(23,10,24,10),(44,14,46,14),(50,5,51,5))|{(41,23)};coins=[(4,8),(5,8),(6,8),(23,8),(24,8),(31,19),(31,20),(35,18),(35,19),(40,18),(40,19),(44,3),(44,4),(44,5)];moons=[(5,4),(41,22),(36,7),(54,3),(17,29)]
    q=S
    for x0,y0,x1,y1 in((26.4,20,27.2,22),(44,15,47,17),(43.5,20,47,24),(29,6,30,9),(34,10,39,13),(30.6,11,31.7,13),(21,16,21.4,17)):q[int(y0*16):int(y1*16),int(x0*16):int(x1*16)]=0
    q[13*16:14*16,3*16:8*16]=0;q[16*16:17*16,int(20.4*16):int(20.6*16)]=1;q[16*16:17*16,int(21.4*16):int(21.6*16)]=1
    M=shade('2',80,32);q[11*16:14*16,3*16:8*16]=np.where(M[11*16:14*16,3*16:8*16]>0,1,0)
    yy,xx=np.mgrid[:S.shape[0],:S.shape[1]]
    for x in(30.5,33.5,36.5,39.5,42.5,45.5):q[((xx-x*16)**2+(yy-25.9*16)**2<27**2)&((yy<26*16)|(yy>=27*16))]=0
    for x in(57.5,):q[12*16:15*16,56*16:59*16]=0
    for x in(64,67,70):q[9*16:12*16,x*16:(x+3)*16]=0
    a=area('2',S,op,'ShadowBlue','Sub1',light=[(x*16+6,23*16,x*16+11,26*16,1) for x in(30,33,36,39,42,45)],semi=W((16,26,18,26),(29,22,31,22),(36,21,39,21),(43,7,45,7)),clear=don|set(coins)|set(moons)-{(36,7)}|W((66,2,70,2),(76,7,77,8),(13,25,14,26),(20,11,21,20),(4,26,4,27),(47,20,51,24),(29,9,29,9),(1,28,2,28),(6,29,7,29)),**KW)
    a.solid|=W((29,26,46,26));a.tile(64,*don);a.tile(66,*W((66,2,70,2)));a.tile(1,*W((76,7,77,8),(44,16,46,16)));a.item(2001,*coins);a.item(2024,*moons)
    for x in(19,20,21):
        for y in(5,6):O(a,6041,x+.5,y)
    for x in(20,21):O(a,6019,x+.5,21,Length=10)
    for x in(34,35,36,37,38):O(a,6033,x+.5,14,Direction=1)
    O(a,6033,29.5,10,Direction=1)
    for x in(30.5,33.5,36.5,39.5,42.5,45.5):E(a,3048,x,27.4)
    for x,y in((57.5,15),(65.5,12),(68.5,12),(71.5,12)):O(a,6045,x,y)
    O(a,6003,45.5,20,Length=3);O(a,6054,49.5,25);a.item(2002,(6,29));O(a,6035,7,30,GenerateType=1,Interval=8,MaxCount=1)
    a.mapobj(1001,1,27,Direction=1,Length=3,UseAsExitIndex=1);a.mapobj(1001,64,14,Direction=1,Length=2,PipeType=4,StageName='Sub1',ExitIndex=2);a.mapobj(1001,20,28,Direction=2,Length=32,UseAsExitIndex=2)
    O(a,6018,13.5,27);O(a,6023,4.5,28,PairIndex=1,Locked=True,StageName='Sub2');a.mapobj(1011,78,16);return a
def red():
    S=shade('3',64,17);op=W((2,3,28,5),(13,6,14,6),(29,3,52,13));yy,xx=np.mgrid[:S.shape[0],:S.shape[1]]
    S[3*16:6*16,13*16:15*16]=0;S[6*16:7*16,13*16:15*16]=0;S[(xx-40.5*16)**2+(yy-4.7*16)**2<28**2]=0;S[4*16:7*16,39*16:int(42.6*16)]=0
    Q=shade('3',64,17,.72);S[int(3.4*16):6*16,15*16-2:18*16]=Q[int(3.4*16):6*16,15*16-2:18*16]
    S[12*16:14*16,40*16:41*16]=0;S[:3*16]=1;S[:,53*16:]=1;S[14*16:]=1;S[4*16:6*16,3*16:4*16]=0
    a=area('3',S,op,'ShadowRed','Sub2',up=1,vp=1,**KW)
    O(a,6023,3.5,6,PairIndex=1,StageName='Sub1');a.item(2002,(13,5));O(a,6018,12,6);E(a,3048,40.5,6.2);E(a,3042,44,14)
    for x,g in((32.5,-90),(48.5,90)):E(a,3056,x,8.5,Length=5,Speed=1.,InitialAngle=g)
    for x in(32,39,41,48):O(a,6033,x+.5,4,Direction=3)
    O(a,6023,40.5,14,PairIndex=2,StageName='Sub3');a.mapobj(1011,53,0);return a
def out():
    """the way out: a small room behind the EXIT door"""
    S=np.ones((16*16,32*16),np.float32);op=W((2,6,29,12));put(S,op,0);
    a=area('4',S,op,'ShadowRed','Sub3',vp=1,**KW);O(a,6023,4.5,13,PairIndex=2,StageName='Sub2');a.obj(6028,24*16+8,13*16);return a
def moons():
    """the key coins of the video: a turning moon, its exact outline from the video, coloured as its little picture in the counter"""
    B=np.load(Y+'v0.npz')['b'];c=np.load(Y+'cam2.npy');o=np.load(Y+'m1.npz')['o'];M=[]
    for i,w in((68,17),(64,13),(60,7),(64,13)):
        q=np.unpackbits(B[i]).reshape(240,416);x=23*16+o[0]-c[i,0];y=22*16+o[1]-c[i,1];p=1-q[y:y+16,x:x+16];xs=np.nonzero(p)[1];p=np.pad(p[2:16,xs.min():xs.max()+1],((2,1),((w-np.ptp(xs)-1)//2,)*2))
        k=p>0;a=ndimage.binary_erosion(k);b=ndimage.binary_erosion(a);I=np.zeros(k.shape+(4,),np.uint8);I[k]=(40,32,0,255);I[a]=(255,250,205,255);I[b]=(248,216,80,255)
        if w==7:I[k]=(255,250,205,255)
        M.append(I)
    return M
if __name__=='__main__':
    K=moons()
    for n,c in(('ShadowGrey',(116,116,116)),('ShadowBlue',(70,90,200)),('ShadowRed',(248,0,0))):theme(n,c,moon=K)
    L=[]
    for f in(grey,blue,red,out):L.append(f());print(f.__name__,L[-1].w,L[-1].h)
    write('Shadow Puppets (recreation)',"TheLBcats (recreated from the author's own video)",L,[(2*16,29*16),(2*16,26*16),(5*16,5*16),(5*16,12*16)],time=800)
