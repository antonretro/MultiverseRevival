"""Honeycomb Hustle & Buzzle: a climb through a hive"""
from ho_art import *
UP=12                                                       # rows added above the video's top: the way out was never shown
def W(*L):return rects(*[(a,b+UP,c,d+UP) for a,b,c,d in L])
M_,no=load('ho/map.npy',5,6,32,83);A=np.concatenate([np.zeros((UP*16,512,3),np.float32),M_]);NO=np.concatenate([np.zeros((UP*16,512),bool),no])
solid=W((0,0,1,82),(2,0,9,8),(18,0,25,8),(18,9,20,12),(24,9,25,82),(2,13,5,16),(2,25,5,28),(12,21,15,24),(12,29,19,32),(0,41,19,44),(2,45,5,55),(16,45,19,48),(16,53,23,55),(2,56,5,60),(8,73,11,76),(16,61,19,68),(12,65,15,68),(0,81,15,82))-W((5,47,5,48),(1,73,1,80))
semi=W((12,5,15,5),(16,21,19,21),(4,33,11,33),(8,37,15,37),(20,41,23,41),(8,49,11,49),(2,69,5,69),(8,65,11,65),(20,61,23,61),(12,73,19,73),(16,77,23,77))
donut=W((8,21,11,21),(6,25,9,25),(8,29,11,29),(12,53,15,53),(2,65,5,65),(4,73,7,73),(18,81,21,81));flip=W((2,21,5,21),(2,37,3,37),(20,73,23,73));red=W((10,5,11,5),(16,5,17,5),(20,21,23,21),(20,29,23,29),(5,9,5,12));blue=W((20,13,20,13),(20,14,23,14),(15,25,15,28))
coin=W((9,12,10,12),(13,8,14,8),(17,20,18,20),(21,12,21,12),(23,12,23,12),(22,13,22,13),(9,32,10,32),(9,40,10,40),(5,48,5,48),(9,52,10,52),(13,72,14,72),(17,76,18,76),(21,64,22,64),(3,68,4,68),(13,56,14,56),(21,48,22,48));key=W((3,11,3,11),(22,27,22,27),(9,35,9,35))
hives=[(10,14.2),(14,10.2),(14,18.2),(22,44.1),(22,50.1),(10,54.1),(9.9,62.3),(13.9,58.2),(21.9,66.2)]
LEDGE=[(6,73),(6,69),(12,59,2),(6,29),(6,25),(10,21)]   # rows of the finished stage: the way up for anyone who does not want to bounce from barrel to barrel
STEPS=[]                                # ours: a bounce here is 4 tiles, in the video's build it was 6
big=W((21,9,23,12),(21,77,23,79))
def put(d,q):A[(d[1]+UP)*16:(d[1]+UP)*16+16,d[0]*16:d[0]*16+16]=A[(q[1]+UP)*16:(q[1]+UP)*16+16,q[0]*16:q[0]*16+16]
CLOUD=['......######........','....##########......','...############.###.','.###################','####################','####################','.##################.','..####..######..##..']
def clouds(A,sky):
    """the video smears the drifting clouds: out with them, and a drawn one in the same colour at each place"""
    m=(A[...,2]>A[...,0]-4)&(A[...,1]>185)&(A[...,2]>185);m[:UP*16]=0;lb,n=nd.label(nd.binary_dilation(m,iterations=3));col=np.median(A[m],0) if m.any() else np.array([200,226,216.]);spots=[nd.center_of_mass(lb==i) for i in range(1,n+1) if (m&(lb==i)).sum()>60]
    A[nd.binary_dilation(m,iterations=2)&(np.abs(A-sky).sum(2)<130)]=sky;c=np.array([[ch=='#' for ch in r] for r in CLOUD]).repeat(1,0)
    for cy,cx in spots:
        y,x=int(cy)-4,int(cx)-10
        for j in range(8):
            for i in range(20):
                if 0<=x+i<A.shape[1] and c[j,i] and np.abs(A[y+j,x+i]-sky).sum()<40:A[y+j,x+i]=np.minimum(col+(14 if j<3 else 0),255) if j<6 else col-14
def specks(A):
    """after the clean-up: what is left of the drifting clouds, thin lines and dots alone in the sky"""
    v,n=np.unique(A[UP*16:].reshape(-1,3),axis=0,return_counts=True);g=(v[:,0]>200)&(v[:,2]>140)&(v[:,2]<v[:,0]-30);sky=v[g][np.argmax(n[g])];d=np.abs(A-sky).sum(2)
    A[(d<45)&~nd.binary_dilation(d>150,iterations=2)]=sky;lb,_=nd.label(np.abs(A-sky).sum(2)>9,np.ones((3,3)))
    for i,b in enumerate(nd.find_objects(lb),1):
        k=lb[b]==i
        if k.sum()<30 or b[0].stop-b[0].start<3:A[b][k]=sky
COMB=['.oooooooooooooo.','ohhhhhhhhhhhhhho','ohggggggggggggdo','oggggggggggggggo','odggddggddggddgo','.odgoodgoodgoodo','..oo..oo..oo.oo.']
def ledge(x,y,n):
    """a drawn comb ledge, in the hive's own golds"""
    C=dict(o=(66,34,10),h=(238,204,112),g=(206,158,66),d=(150,100,36));w=n*16
    for j,row in enumerate(COMB):
        for i in range(w):
            k=row[0] if i==0 else row[15] if i==w-1 else row[4+(i%4)+(0 if j<4 else 0)] if 0<i<w-1 else '.'
            if k!='.':A[y*16+j,x*16+i]=C[k]
def build():
    # everything that is an object of its own comes out of the picture
    out=set(donut|flip|red|blue|coin|key|big)|W((14,45,15,46),(17,33,18,34),(0,79,1,80),(21,38,22,40),(5,80,5,80),(6,78,6,79),(20,38,22,38))
    for x,y in hives:out|=W((int(x*16-17)//16,int(y*16-18)//16,int(x*16+16)//16,int(y*16+19)//16))
    seen={(x,y) for y in range(UP,95) for x in range(26) if NO[y*16:y*16+16,x*16:x*16+16].mean()<=.03};m,_=cellstat(A)
    top=W((0,0,25,4));gold=[(x,y) for x,y in W((2,5,7,6))]
    for x,y in sorted(top|{(x,y) for y in range(96) for x in range(26,32)}|{c for c in solid if c not in seen}):  # the smeared or unseen parts of the walls: whole honeycomb
        if y>=95:continue
        if (x,y) in solid or x>=26:s=gold[(x%2)+(y%2)*6] if y!=UP else (2+x%3,13+UP);A[y*16:y*16+16,x*16:x*16+16]=A[s[1]*16:s[1]*16+16,s[0]*16:s[0]*16+16]
    beige=np.zeros((16,16,3),np.float32)+np.median(A[(10+UP)*16:(10+UP)*16+16,7*16:8*16].reshape(-1,3),0);dark=lambda x,y:A[(6+UP+(y%2))*16:(7+UP+(y%2))*16,x*16:x*16+16]
    for y in range(0,UP+5):
        for x in range(2,26):
            if (x,y) not in solid:A[y*16:y*16+16,x*16:x*16+16]=beige if not(12<=x<=15 and y>=UP) else dark(x,y)
    for y in range(UP):
        for x in(0,1,24,25):solid.add((x,y))
        for x in(0,1,*range(24,32)):s=gold[(x%2)+(y%2)*6];A[y*16:y*16+16,x*16:x*16+16]=A[s[1]*16:s[1]*16+16,s[0]*16:s[0]*16+16]
    heal(A,{c for c in out if c[1]>=UP+5}|{(x,y) for x in range(2,24) for y in range(UP+5,95) if (x,y) not in seen},bad=set(out))
    for y in range(42,53):
        for x in range(20,24):put((x,y),(x,46+y%2))
    for x in range(12,16):put((x,0),(x,5))
    for x in(*range(0,9),*range(19,26)):put((x,5),(x,3))      # the heads-up display's shadow
    for x in range(12,16):put((x,2),(x,5))                    # a step halfway, so the last jump is an easy one
    for y in range(6,21):
        for x in range(12,16):put((x,y),(x,14+y%2))
    for d,q in(((24,81),(24,79)),((25,81),(25,79)),((1,81),(3,81)),((0,81),(4,81)),((1,80),(2,80)),((0,80),(2,80))):A[(d[1]+UP)*16:(d[1]+UP)*16+16,d[0]*16:d[0]*16+16]=A[(q[1]+UP)*16:(q[1]+UP)*16+16,q[0]*16:q[0]*16+16]
    # the added room at the top gets the same trimmed walls as the rest of the hive
    for y in range(UP):put((1,y-UP),(1,30+y%4));put((24,y-UP),(24,54+y%4));put((25,y-UP),(25,54+y%4))
    for x,y in W((18,5,25,8)):
        if (x,y-UP) in seen or True:
            if x>18:A[y*16:y*16+16,x*16:x*16+16]=A[(5+UP+(y%2))*16:(6+UP+(y%2))*16,(2+x%2)*16:(3+x%2)*16]
    for y in(5,6,7):put((18,y),(12,22))
    clouds(A,beige[0,0])
    for x,y,*n in LEDGE:ledge(x,y,n[0] if n else 3)
    semi.update((x+i,y) for x,y,*n in LEDGE for i in range(n[0] if n else 3))
    global B;B=np.concatenate([A,A[-16:]]);S=set(solid)|{(x,95) for x,y in solid if y==94}|{(x,y) for x in range(26,32) for y in range(96)}
    a=Area(B,S,semi|W((12,0,15,0),(12,2,15,2)),theme='Honeycomb',pages=2,vpages=6,Time=999,MaxHP=6,InitialHP=3,AbilityFlag=0x12b3);a.scenery(after=specks)
    a.tile(64,*donut);a.tile(152,*flip);a.tile(178,*red);a.tile(183,*blue);a.item(2001,*coin);a.item(2024,*key);a.item(2039,(22,10+UP));a.item(2037,(22,78+UP))
    H=dict(AbleToFlip=False,CanBeEaten=False,OnHitFireBall=3,OnHitIceBall=2,OnHitBoomerang=3,OnHitShell=3,OnHitObject=3)
    hv=hive(140,165,191);a.kind('HiveBarrel',[hv],Behavior=0,HitBoxWidth=28,HitBoxHeight=37,OnStomp=2,OnHitSpinJump=2,CanHurtPlayer=False,HP=9999,**H)
    b=[grab(20,330,104,366,132)[:,::-1],grab(170,168,95,204,123)[:,::-1]];a.kind('Bee',b,delay=4,Behavior=3,FlyStyle=7,FlyAngle=0.0,FlySpeed=0.9,FlyDistance=56.0,HitBoxWidth=14,HitBoxHeight=11,OnStomp=5)
    for x,y in hives+STEPS:a.enemy('HiveBarrel',x*16,(y+UP)*16+18)
    for x,y in((21,71.5),(21,75.5),(10.5,74.5),(18,64),(10,34.5),(9.5,51),(20,47),(7,58),(20,17),(5,24),(13,23),(18,35)):a.enemy('Bee',x*16,(y+UP)*16+8)
    c=dict(Color=1);a.mapobj(1001,1,79+UP,Direction=5,Length=2,**c);a.mapobj(1001,14,45+UP,Direction=2,Length=2,PipeType=2,ExitIndex=2,**c);a.mapobj(1001,17,34+UP,Direction=4,Length=2,UseAsExitIndex=2,**c)
    a.obj(6023,22*16,41*16+UP*16,PairIndex=1,Locked=True,StageName='');a.obj(6023,21*16+8,(13+UP)*16,PairIndex=1,StageName='')
    a.obj(6018,4*16+8,(41+UP)*16);a.mapobj(1003,3,80+UP);a.obj(6032,5*16,UP*16,NpcType=0,Message='This is a rebuild of Honeycomb Hustle and Buzzle, made from a video. The top of the hive was never shown.');a.obj(6029,21*16,UP*16);return a
if __name__=='__main__':
    theme('Honeycomb',(218,198,160));a=build();write('Honeycomb Hustle & Buzzle (recreation)',"TheLBcats (recreated from neoarc's 2025 showcase)",[a],[(4*16,(81+UP)*16-8)])
