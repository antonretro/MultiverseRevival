"""gi.py: Gravity Insanity by TheLBcats, rebuilt from the video "3 Levels From Me" (maps, cell kinds and coins from gigrab/gicells/coins)
red fields = note blocks hidden in the floor (he sinks 3 px and flies), blue fields = the look of falling, yellow boxes = pipes, sideways arrows = Slow belts in the floor"""
import sys,os,json
sys.path[:0]=[os.path.dirname(os.path.abspath(__file__))]
import numpy as np
from PIL import Image
from kb import *
Y='C:/mvr_video/yt/gi/';OX=2;Z=np.load(Y+'cells.npz');GR=np.load(Y+'grid.npz');COINS=json.load(open(Y+'coins.json'))
MAP={n:np.asarray(Image.open(Y+n+'.png').convert('RGB')).astype(np.float32) for n in('M2','M3','M4','M5','M6','B1')}
CLEAN={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,22,27,32,40,41,42,43,45,46,47,48,49,52,53,54,61,62,63,74,83,85,86}
FIELD=dict(b={0,2,6,12,22,53,54,62},r={1,4,10,18,40,43,74,83,85},d={5,61,63},w={3,7,8,9,11,13,14,15,16,17,27,32,41,42,45,46,47,48,49,52,86})
NOTE=4
def cellmap(n,fix=()):
    """letters: w wall, b blue, r red, d dark; fix = (letter, x0, y0, x1, y1), last word"""
    g=GR[n];H,W=g.shape;L=np.full((H,W),'?')
    for y in range(H):
        for x in range(W):L[y,x]={'#':'w','.':'d'}.get(str(g[y,x]),str(g[y,x]))
    for c,x0,y0,x1,y1 in fix:L[y0:y1+1,x0:x1+1]=c
    for y,x in np.argwhere(L=='?'):
        o=[(abs(x-b)+abs(y-a)*1.1,L[a,b]) for a in range(max(0,y-4),min(H,y+5)) for b in range(max(0,x-4),min(W,x+5)) if L[a,b] in'brd'];L[y,x]=min(o)[1] if o else 'w'
    return L
ZONE=dict(M2=[(1,4,2,13),(8,4,9,11),(16,4,17,17),(23,4,24,13),(8,18,11,25),(15,18,20,27)],M3=[(1,3,2,12),(7,3,12,12),(17,3,22,12)],M4=[(1,4,8,27),(12,4,13,27),(17,4,24,27)],
 M5=[(1,4,2,27),(7,4,10,27),(11,4,14,27),(15,4,18,27),(23,4,24,27)],M6=[(1,1,2,12),(5,1,6,12),(19,1,20,12),(23,1,24,12)],
 B1=[(5,25,22,26),(5,35,10,36),(17,35,24,36),(9,47,13,48),(17,47,24,48),(7,55,22,56),(7,59,8,60),(21,59,22,64),(9,29,10,30)])      # fields whose arrows keep one step; in the shaft: the sideways lanes
def paint(n,L):
    """every cell from the map where it is clean, else from the nearest clean cell of the same zone in step with the 32 px repeat"""
    g=Z['g_'+n];M=MAP[n];H,W=L.shape;P=np.zeros((H*16,W*16,3),np.float32);bad=0
    cut=lambda x,y:Z['K'][int(g[y,x])].astype(np.float32)          # the kind's own clean picture
    ok={c:[(x,y) for y in range(H) for x in range(W) if L[y,x]==c and int(g[y,x]) in FIELD[c]] for c in'brdw'}
    side=lambda x,y:tuple(0<=x+a<W and 0<=y+b<H and L[y+b,x+a]!='w' for a,b in((-1,0),(1,0),(0,-1),(0,1),(-1,-1),(1,-1),(-1,1),(1,1)))
    S={(x,y):side(x,y) for x,y in ok['w']}
    for y in range(H):
        for x in range(W):
            c=L[y,x]
            if (x,y) in ok[c] if c!='w' else (x,y) in S:p=(x,y)
            else:
                bad+=1;q=[(abs(a-x)+3*abs(b-y),a,b) for a,b in ok[c] if (a-x)%2==0 and (b-y)%2==0 and (c!='w' or S[a,b]==side(x,y))] or [(abs(a-x)+3*abs(b-y),a,b) for a,b in ok[c]]
                p=min(q)[1:]
            P[y*16:y*16+16,x*16:x*16+16]=cut(*p)
            if c in'br':                                              # a field: the middle of the nearest clean cells in step, straight from the map
                zn=lambda a,b:next((i for i,(x0,y0,x1,y1) in enumerate(ZONE[n]) if x0<=a<=x1 and y0<=b<=y1),-1)
                if n=='B1':zf=zn;zn=lambda a,b:{-1:-1,0:0,1:0,6:0,7:0}.get(zf(a,b),2)                # lanes to the right, lanes to the left
                k=zn(x,y);o=sorted((abs(a-x)+abs(b-y),a,b) for a,b in ok[c] if (a-x)%2==0 and (b-y)%2==0 and zn(a,b)==k and OX+a*16+16<=M.shape[1])[:7]
                if not o:print('no sample',n,x,y)
                else:P[y*16:y*16+16,x*16:x*16+16]=np.median(np.stack([M[b*16:b*16+16,OX+a*16:OX+a*16+16] for _,a,b in o]),0)
    print(n,'cells mended',bad);return P
def box(n,x,y):M=MAP[n];return M[y*16:y*16+32,OX+x*16:OX+x*16+32].copy()
def amps():
    """both amps, dark / lit / bright, cut out of the frames by their circle and their sparks"""
    q=np.load(Y+'b1a.npz');p=q['p']-q['p'].min(0);F=np.load(Y+'v2.npy',mmap_mode='r');F0=np.load(Y+'v0.npy',mmap_mode='r');out={}
    for n,cx,cy,h,r in(('big',14*16,22*16,40,31.5),('small',14*16+8,29*16+8,20,13.2)):
        fr={}
        for i in range(len(p)) if n=='big' else range(70,106):
            x,y=(int(OX+cx-p[i][0]-h),int(cy-p[i][1]-h)) if n=='big' else (266-h,105-h)   # the small one: the first room, camera still
            if not(0<=x<=416-2*h and 45<=y<=240-2*h):continue
            c=np.asarray(F[int(q['a'])+i] if n=='big' else F0[i])[y:y+2*h,x:x+2*h].astype(int);m=c[h-6:h-1,h-2:h+3].mean((0,1));k='dark' if m[2]>m[1]-22 else 'lit' if m[2]>85 else 'bright';fr.setdefault(k,[]).append(c)
        yy,xx=np.mgrid[:2*h,:2*h]+.5;C=np.hypot(xx-h,yy-h)<=r
        for k,v in fr.items():
            c=np.median(np.stack(v),0);s=(c[...,0]>215)&(c[...,1]>215)&(c[...,2]<90);out[n,k]=np.dstack([c,(C|s)*255.]).astype(np.uint8)
        print(n,{k:len(v) for k,v in fr.items()})
    return out
AMP=dict(Behavior=3,FlyStyle=7,FlyAngle=90,FlyDistance=0,FlySpeed=0.0,AbleToFlip=False,OnStomp=1,OnHitSpinJump=1,OnHitFireBall=1,OnHitShell=1,OnHitObject=1,OnHitIceBall=1,OnHitBoomerang=1,CanBeEaten=False)
class Room(Area):
    def json(s,start):j=super().json(start);j.update(AbilityFlag=0x100|0x800|0x1000,InitialHP=3,MaxHP=3,Gravity=s.pull);return j
def blue(p):
    """the grey station's wall in the shaft's blue: the video has the same tiles in both colours"""
    K=Z['K'].astype(np.float32);a=np.concatenate([K[i].max(2).ravel() for i in(8,13,11)]);c=np.concatenate([K[i].reshape(-1,3) for i in(9,15,16)]);v=p[...,:3].max(2);L=np.unique(a);o=np.stack([np.median(c[a==q],0) for q in L])
    i=np.abs(v[...,None]-L).argmin(2);return o[i]
def room(parts,theme,name,h,w,pull,top=1):
    """parts: (map, letters, x cell); everything else of the page is wall"""
    f=paint(parts[0][0],parts[0][1]);T=wallfill(parts[0][0],f,parts[0][1]);P=np.tile(T,(h//2+1,w//2+1,1))[:h*16,:w*16].copy();solid=rects((0,0,w-1,h-1))
    for n,L,x0 in parts:
        q=f if n==parts[0][0] else paint(n,L);H,W=L.shape;P[top*16:(top+H)*16,x0*16:(x0+W)*16]=q;solid-={(x0+x,top+y) for y,x in np.argwhere(L!='w')}
    a=Room(P,solid,theme=theme,name=name,dy=0,vpages=h//16);a.pull=pull;a.top=top;a.pic=P;a.front=[];return a
def wallfill(n,f,L):
    if n!='M2':w=wallfill('M2',paint('M2',main_letters()),main_letters());return blue(w) if n=='B1' else w      # the plain wall is best seen in the first room
    H,W=L.shape
    for y in range(0,H-1):                                            # 2 x 2 cells of plain wall, in step
        for x in range(0,W-1,1):
            if (x%2,y%2)==(0,0) and (L[max(0,y-1):y+3,max(0,x-1):x+3]=='w').all() and x>0:return f[y*16:y*16+32,x*16:x*16+32]
    return f[-32:,:32]
def pipe(a,x,y,d,b,**k):
    """a yellow box: the pipe behind it, the box in front; d: 1 up, 4 down, 2 mouth left, 3 mouth right"""
    y+=a.top;px,py={1:(x,y),4:(x,y+1),2:(x,y),3:(x+1,y)}[d];a.mapobj(1001,px,py,Direction=d,Length=2,**k);a.solid-=rects((x,y,x+1,y+1));a.art('box',b);a.front.append((x*16+16,y*16+32,'box'))
def note(a,*L):
    for x0,y,x1 in L:
        for x in range(x0,x1+1):a.solid.discard((x,y+a.top));a.tile(NOTE,(x,y+a.top))
def belt(a,x0,x1,y,d):
    """a Slow belt in the floor row y, the floor's own picture in front of it"""
    y+=a.top;n=x1-x0+1;a.obj(6030,(x0+n/2)*16,y*16+16,Length=n,Direction=d,Speed=0);k=a.art(f'floor_{x0}_{y}',a.pic[y*16:y*16+16,x0*16:(x1+1)*16].copy());a.front.append(((x0+n/2)*16,y*16+16,k))
def fill(a,n,x0,small,big=(),no=()):
    """amps and coins of one map"""
    for x,y in small:a.enemy(TAG+'Amp',(x0+x)*16+8,(y+a.top)*16+8+SM_H/2)
    for x,y in big:a.enemy(TAG+'Giant Amp',x0*16+x*16,(y+a.top)*16+BG_H/2)
    g=Z['g_'+n];f=set();F50={103,114,116,121,124,133,144}
    for y,x in np.argwhere(np.isin(g,list(F50))):
        f.add((int(x),int(y)))
    done=set()
    for x,y in sorted(f):
        if (x,y-1) not in f and (x,y) not in done:a.item(2039,(x0+x,y+a.top));done.add((x,y))
    a.item(2001,*[(x0+x,y+a.top) for x,y in COINS[n] if (x,y) not in f and (x,y-1) not in f and (x,y+1) not in f and (x0+x,y+a.top) not in a.solid and (x,y) not in no])
def lift(a,x0,x1,y,src):
    """the yellow checkered boards: one-way"""
    y+=a.top
    for x in range(x0,x1+1):a.semi.add((x,y));a.A[y*16:y*16+LH,x*16:x*16+16]=src[:LH]
LH=11
def smalls(n):return [(int(x),int(y)) for y,x in np.argwhere(Z['g_'+n]==19)]
SM_H,BG_H=20,46
def kinds(a,w=18,g=46):
    A=AM;a.kind(TAG+'Amp',[A['small',k] for k in('dark','lit','bright')],delay=16,HitBoxWidth=w,HitBoxHeight=SM_H,**AMP);a.kind(TAG+'Giant Amp',[A['big',k] for k in('dark','lit','bright')],delay=16,HitBoxWidth=g,HitBoxHeight=BG_H,**AMP)
def finish(a):
    a.scenery()
    for X,Yy,k in a.front:a.obj(6040,X,Yy,PixelArtID=k,Scale=1,IsFront=True)
    return a
KW=dict(PipeType=2,StageName='')
def main_letters():
    L=cellmap('M2',[('w',0,0,25,3),('d',3,4,7,5),('d',19,4,22,5),('d',11,10,15,11),('w',0,12,15,17),('w',18,12,25,17),('d',0,18,7,19),('d',21,18,25,19),('d',0,24,7,25),('d',21,24,25,25),('b',8,18,11,25),('d',0,26,14,27),('d',12,24,14,25),('r',15,18,20,25),('r',15,26,18,27),('b',22,4,24,11) if 0 else ('b',23,4,24,13)])
    L[12:14,1:3]='r';L[11,0]='w';return L
def main():
    L=main_letters();a=room([('M2',L,0)],'GravityStation',None,32,32,.04);b=box('M2',12,10);k=dict(KW)
    pipe(a,24,18,2,b,ExitIndex=1,**k);pipe(a,0,18,3,b,UseAsExitIndex=1);pipe(a,0,24,3,b,ExitIndex=2,**k);pipe(a,24,24,2,b,UseAsExitIndex=2)
    pipe(a,23,12,1,b,ExitIndex=3,**k);pipe(a,1,12,1,b,UseAsExitIndex=3,PipeType=6,StageName='');pipe(a,12,10,2,b,PipeType=4,StageName='Sub1',ExitIndex=1)
    note(a,(15,28,18),(19,26,20));fill(a,'M2',0,smalls('M2'));lift(a,2,12,26,LIFT);kinds(a);return finish(a)
def three():
    L=cellmap('M3',[('w',0,0,25,2),('b',1,3,2,12),('d',3,3,6,4),('d',13,3,16,4),('d',3,11,6,12),('d',13,11,16,12),('r',7,3,12,12),('b',17,3,22,12),('d',23,3,24,12)])
    a=room([('M3',L,0)],'GravityStation','Sub1',16,32,.04,top=0);pipe(a,1,3,4,LB,UseAsExitIndex=1);pipe(a,23,11,2,LB,PipeType=4,StageName='Sub2',ExitIndex=1);a.obj(6018,5*16+8,13*16)
    note(a,(7,13,12));fill(a,'M3',0,smalls('M3'),no={(18,4),(20,5),(21,7)});kinds(a);return finish(a)
def fourfive():
    A=cellmap('M4',[('w',0,0,25,3),('d',9,4,11,5),('d',14,4,16,5),('r',12,4,13,27),('b',1,4,8,27),('b',17,4,24,27),('w',2,26,3,27),('w',6,26,7,27),('w',21,26,22,27)]);B=cellmap('M5',[('w',0,0,25,3),('r',1,4,2,27),('r',23,4,24,27),('r',11,4,14,27),('b',7,4,10,27),('b',15,4,18,27)])
    a=room([('M4',A,0),('M5',B,26)],'GravityStation','Sub2',32,64,.04);k=dict(KW);up=dict(PipeType=6,StageName='')
    pipe(a,12,26,1,LB,UseAsExitIndex=1,**up);pipe(a,23,26,1,LB,ExitIndex=1,**k);pipe(a,4,26,1,LB,ExitIndex=2,**k);pipe(a,27,26,1,LB,UseAsExitIndex=2,**up);pipe(a,49,26,1,LB,**up);pipe(a,38,5,4,LB,PipeType=4,StageName='Sub3',ExitIndex=1)
    note(a,(37,28,40));fill(a,'M4',0,smalls('M4'));fill(a,'M5',26,smalls('M5'));lift(a,36,41,18,LIFT);kinds(a);return finish(a)
def six():
    L=cellmap('M6',[('w',0,0,25,0),('w',3,3,4,12),('w',7,1,8,10),('w',17,1,18,10),('w',21,3,22,12),('r',1,1,2,12),('d',3,1,4,2),('b',5,1,6,12),('d',7,11,8,12),('d',9,1,16,12),('d',17,11,18,12),('r',19,1,20,12),('d',21,1,22,2),('b',23,1,24,12),('w',25,0,25,14)])
    a=room([('M6',L,0)],'GravityStation','Sub3',16,32,.04,top=0);pipe(a,1,11,1,LB,UseAsExitIndex=1,PipeType=6,StageName='');a.mapobj(1001,23,11,Direction=1,Length=2,PipeType=4,StageName='Sub4',ExitIndex=1,Color=3);a.obj(6018,12*16+8,13*16)
    note(a,(19,13,20));fill(a,'M6',0,[],[(13,3.5)]);lift(a,9,16,6,LIFT);kinds(a);return finish(a)
TAG=''
def shaft():
    global TAG;TAG='Shaft '                                        # touch boxes a little narrower: the drop is hard enough
    L=cellmap('B1',[('w',0,0,25,0),('r',1,1,2,114),('d',3,1,4,2),('w',3,3,4,114),('r',5,1,14,2),('b',15,1,24,2),('d',15,73,24,74),('w',0,115,25,116),('w',25,0,25,116)])
    a=room([('B1',L,0)],'GravityShaft','Sub4',128,32,.01,top=10);k=dict(KW);BB=box('B1',19,39)
    pipe(a,1,113,1,BB,UseAsExitIndex=1,PipeType=6,StageName='');pipe(a,19,29,2,BB,ExitIndex=2,**k);pipe(a,19,39,3,BB,UseAsExitIndex=2)
    a.obj(6018,15*16+8,41*16+a.top*16);a.obj(6028,18*16,75*16+a.top*16);R=[]
    note(a,(11,15,16),(17,23,18),(11,31,11),(13,37,14),(5,49,6),(23,65,24),(15,115,24))      # under the up arrows
    for q in((5,22,27,1),(5,12,37,1),(15,24,37,0),(7,13,49,0),(16,24,49,0),(7,22,57,0),(7,8,61,1),(21,22,65,1)):belt(a,*q)      # where the arrows point sideways
    S=[c for c in smalls('B1') if c!=(16,87)];G=[(int(x),int(y)+1) for y,x in np.argwhere(Z['g_B1']==65)]+[(int(x)+.5,int(y)+1) for y,x in np.argwhere(Z['g_B1']==73)]+[(20,4)]
    fill(a,'B1',0,S,G);kinds(a,15,38);TAG='';return finish(a)
def dots(theme):
    """hidden note blocks: one barely visible dot, else the game draws its own block"""
    for B in(OUT+'SMW/',SM):
        f=B+f'Sprite/Tile{theme}Stage.png';T=np.asarray(Image.open(f).convert('RGBA')).copy();q=NOTE;T[q//16*16:q//16*16+16,q%16*16:q%16*16+16]=0;T[q//16*16+15,q%16*16+8]=(60,40,30,40);Image.fromarray(T).save(f)
def packs(A):
    """the two themes for the editor: the grey station and the blue shaft, each in front of its own brick wall"""
    import pack
    for n,sh,areas,k,bg in(('GravityStation','Gravity Station',A[:4],5,(12,28,30)),('GravityShaft','Gravity Shaft',A[4:],61,(18,20,28))):
        w=np.tile(Z['K'][k].astype(np.float32),(16,32,1));l=dict(Name=n,AutoScrollH=0.,AutoScrollV=0.,FixedTo=1,ScrollRatio=1.,ScrollRatioY=1.,UseSameScrollRatioForXY=False,pic=np.dstack([w,np.full(w.shape[:2],255.)]))
        b=np.dstack([LIFT,np.zeros((16,16))]);b[:LH,:,3]=255.;e=b.copy();e[1:LH-1,0,:3]=0.;f=b.copy();f[1:LH-1,15,:3]=0.
        if n=='GravityShaft':                                          # the station's walls in blue: every shape of ground is seen there
            areas=A[:4]
            for a in areas:a.A=a.A.copy();s=[c for c in a.solid if c[0]<a.w and c[1]<a.h];[a.A.__setitem__((slice(y*16,y*16+16),slice(x*16,x*16+16)),blue(a.A[y*16:y*16+16,x*16:x*16+16])) for x,y in s if a.A[y*16:y*16+16,x*16:x*16+16].size]
        pack.make(n,areas,sh,[l],bg,platform=[e,b,f],order=44)
if __name__=='__main__':
    AM=amps();M=MAP['M5'];LB=box('M4',12,26);b=[(int(x),int(y)) for y,x in np.argwhere(Z['g_M5']==25)];print('lift cells',b[:4]);x,y=b[1];LIFT=M[y*16:y*16+16,OX+x*16:OX+x*16+16].copy()
    for t in('GravityStation','GravityShaft'):theme(t,(16,16,24));dots(t)
    A=[main(),three(),fourfive(),six(),shaft()]
    write('Gravity Insanity (recreation)',"TheLBcats (recreated from the author's own video)",A,[(3*16,29*16),(2*16,6*16),(13*16,26*16),(2*16,10*16),(2*16,122*16)],time=999)
    packs(A)
