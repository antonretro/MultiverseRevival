"""The Pit of 100: one-screen rooms; clear them, take the key, on to the next"""
import sys;sys.path.insert(0,'C:/mvr_video/work/kit')
from kb import *
from scipy import ndimage as nd
F=np.load(R+'pi/f.npy',mmap_mode='r');W=rects;RM=[None]+[np.load(R+f'pi/room{k}.npy').astype(np.float32) for k in range(1,5)]
BG=np.median(RM[1][100:140,200:215].reshape(-1,3),0)
def blob(i,x0,y0,x1,y1,keep=None):
    a=np.asarray(F[i])[y0:y1,x0:x1].astype(np.float32);r,g,b=a[...,0],a[...,1],a[...,2];m=((r>g+45)&(r>170))|(r+g+b<190);m=nd.binary_closing(np.pad(m,3),np.ones((3,3)))[3:-3,3:-3];lb,n=nd.label(m,np.ones((3,3)));k=nd.sum(m,lb,range(1,n+1));m=nd.binary_fill_holes(lb==1+int(np.argmax(k)));ys,xs=np.nonzero(m);return np.dstack([a,m*255.])[ys.min():ys.max()+1,xs.min():xs.max()+1]
_s=np.asarray(Image.open('C:/Users/Anthony/Downloads/Multiverse Revival/Data/v7.25/Resources/GameThemes/SMB3/Sprite/EnemyOverworld.png').convert('RGBA')).astype(np.float32);TAN=[_s[11:27,x:x+16] for x in(0,17)]  # it is SMB3's own Goomba: the game's sprite, not the video's
RED=blob(170,142,62,162,81);KOOPA=blob(406,82,50,108,81)
def room(k):
    """room picture, 26 tiles and the wall going on to the right; heads-up display, door and brick gaps out"""
    A=np.zeros((240,512,3),np.float32);p=RM[max(k,1)].copy();p[15:46,22:140]=BG;p[15:46,335:405]=BG;p[0:15,22:150]=p[0:15,150:278];p[0:15,327:407]=p[0:15,199:279];p[15:46,6:22]=p[111:142,6:22]
    for x0 in(135,279):p[15:46,x0:x0+13]=p[50:81,x0:x0+13]
    A[:,:416]=p[:,6:422]
    if not k:A[16:192,16:400]=BG;A[192:208,16:400]=np.tile(A[192:208,6*16:8*16],(1,12,1));A[192:200,16:400]=BG
    for x in range(26,32):A[:,x*16:x*16+16]=A[:,25*16:26*16]
    return A
def clean(A,cells,src):
    for (x,y),(u,v) in zip(cells,src):A[y*16:y*16+16,x*16:x*16+16]=A[v*16:v*16+16,u*16:u*16+16]
EDGE=W((0,0,31,0),(0,1,0,14),(25,1,31,14),(0,13,31,14))
SP=[(),((10,5,15,5),(1,9,6,9),(19,9,24,9)),((8,5,17,5),(8,6,8,8),(17,6,17,8),(5,9,20,9)),((8,5,17,5),(22,5,24,5),(1,9,8,9),(22,9,24,9),(8,10,8,12)),((5,5,7,5),(9,5,21,5),(1,9,18,9),(21,9,24,9))]
DOOR=[(20,13),(20,9),(14,5),(23,13),(2,13)];ARR=[None,(2,9),(6,13),(21,13),(22,9)]
FOES=[(),(('t',1.9,13),('t',17.7,13)),(('r',9,5),('t',13.5,9),('t',11,13),('t',13,13),('t',15,13)),(('r',9.6,5),('r',11.6,5),('r',23.5,5),('r',4.6,9),('t',6.6,9),('r',22.8,9),('t',14.6,13),('t',18,13)),(('k',5.8,5),('r',12.8,5),*(('r',6.8+2*n,9) for n in range(5)),*(('r',6.8+2*n,13) for n in range(5)))]
KEY=[(),((12,4),(17,12)),((19,8),(9,4),(12,12)),((11,4),(23,8),(16,12)),((6,4),(16,4),(12,8),(14,12))]
def area(k):
    A=room(k);x,y=DOOR[k]
    if k:
        s=slice((y-2)*16,y*16);c0=x*16-6;A[s,c0:c0+30]=BG;                          # the door is an object of its own
        if y==13:A[12*16:13*16,c0:c0+30]=A[12*16:13*16,(10 if k==3 else 16)*16:(10 if k==3 else 16)*16+30]
    if not k:                                                                      # a level has four sub areas at most: the last room stands far right in the main one
        Z=lastroom();A=np.concatenate([A,np.tile(A[:,30*16:32*16],(1,8,1)),Z],1);far={(x+48,y) for x,y in EDGE}|{(x,y) for x in range(32,48) for y in range(15)}
    a=Area(A,EDGE|W(*SP[k])|(set() if k else far)|{(x,-1) for x in range(32 if k else 80)},(),theme='PitOf100',name=f'Sub{k}' if k else None,dy=1,pages=2 if k else 5,MaxHP=10,**({'InitialHP':10} if not k else {}));a.scenery()
    a.kind('PitGoomba',TAN,Behavior=2,WalkStyle=1,WalkSpeed=0.5,HitBoxWidth=14,HitBoxHeight=15,OnStomp=3);a.kind('PitRedGoomba',[RED],Behavior=2,WalkStyle=1,WalkSpeed=0.8,HitBoxWidth=14,HitBoxHeight=15,OnStomp=3)
    for c,fx,fy in FOES[k]:a.enemy({'t':'PitGoomba','r':'PitRedGoomba','k':3004}[c],fx*16,fy*16)
    a.item(2024,*KEY[k])
    if k<4:a.obj(6023,x*16+8,y*16,PairIndex=k+1,Locked=k>0,StageName=f'Sub{k+1}')
    else:a.obj(6023,x*16+8,y*16,PairIndex=5,Locked=True,StageName='')
    if k:a.obj(6023,ARR[k][0]*16+8,ARR[k][1]*16,PairIndex=k,StageName='' if k==1 else f'Sub{k-1}')
    else:
        a.mapobj(1003,3,12);X=48;a.obj(6023,(X+3)*16+8,13*16,PairIndex=5,StageName='Sub4');a.obj(6029,(X+20)*16,13*16)
        a.obj(6032,(X+9)*16,13*16,NpcType=0,Message='This is a rebuild of The Pit of 100, made from a video. Only these rooms were shown, so the pit ends here.')
        for sx,m in((16,'The Pit of 100: beat your way down, one room at a time.'),(18,'Every room has a locked door. Take all the red coins of the room to get its key!')):a.obj(6032,sx*16+8,13*16,NpcType=SIGN,Message=m)
    return a
def lastroom():
    A=room(1)
    for y in(5,9):
        for x in range(1,25):A[y*16:y*16+16,x*16:x*16+16]=RM[1][y*16:y*16+16,6+8*16+ (x%2)*16:6+9*16+(x%2)*16] if y==9 else RM[1][5*16:6*16,6+(2+x%2)*16:6+(3+x%2)*16]
    A[7*16:9*16,20*16-6:20*16+24]=BG
    return A
SIGN=2
if __name__=='__main__':
    theme('PitOf100',tuple(int(v) for v in BG));A0=[area(k) for k in range(5)];write('The Pit of 100 (recreation)',"SanS1m0n (recreated from neoarc's 2025 showcase)",A0,[(4*16,13*16-8)]+[(ARR[k][0]*16+8,ARR[k][1]*16-8) for k in range(1,5)])
    import copy
    for k in range(5):q=copy.copy(A0[k]);q.name=None;write('test','x',[q],[(80,200)],out=R+f't/pi{k}.sfmb_map')
