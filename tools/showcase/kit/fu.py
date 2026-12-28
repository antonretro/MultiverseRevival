"""Futuristic Frenzy"""
import sys;sys.path.insert(0,'C:/mvr_video/work/kit')
from kb import *
from scipy import ndimage as nd
F=np.load(R+'fu/f.npy',mmap_mode='r')
with np.load(R+'fu/pos_3.npz') as z:P={int(i):int(x) for i,x in zip(z['i'],z['x'][:,0])}
A,no=load('fu/map.npy',5,0,208,15);m,s=cellstat(A);G=m[...,0]-.55*(m[...,2]-m[...,0])
def cut(i,cx,cy,w,h):x=5+cx*16-P[i];return np.asarray(F[i])[cy*16:(cy+h)*16,x:x+w*16].astype(np.float32)
SLOW=[(10,4,0),(10,9,0),(28,4,1),(28,9,1),(36,4,0),(36,9,0),(50,11,1),(60,11,0),(68,7,1),(100,7,1),(120,8,0),(130,8,1),(148,9,0),(158,5,1)]
FAST=[(78,9,0),(84,9,1),(90,9,0),(100,8,0),(110,7,1),(110,8,0),(140,9,1),(166,5,0),(176,5,1),(176,8,0),(184,5,0),(184,8,1)]
beam=rects(*[(x,y,x+3,y) for x,y,_ in SLOW+FAST]);FACE=[(46,5),(56,5),(82,5),(88,5),(106,1),(126,1),(145,5),(163,1),(163,12)];face=rects(*[(x,y,x+1,y+1) for x,y in FACE])
COIN=[(11,6),(12,6),(29,6),(30,6),(37,6),(38,6),(51,8),(52,8),(55,3),(56,3),(79,8),(80,8),(85,8),(86,8),(91,8),(92,8),(101,6),(102,6),(111,6),(112,6),(154,7),(155,7),(178,11),(177,12),(178,13),(181,3),(182,3),(185,11),(186,12)]
RED=[(37,12),(185,13)];BIG={(58,2):2037,(101,11):2038,(139,2):2039};big=rects(*[(x-1,y-1,x+1,y+1) for x,y in BIG])
WHITE=rects((18,9,19,9),(22,9,23,9),(36,14,39,14),(54,5,54,5),(59,5,59,5),(60,14,63,14),(100,14,103,14),(140,14,151,14),(158,10,159,10),(161,10,163,10),(166,10,167,10),(184,6,187,6),(184,9,187,9))
WHITE-={(142,14),(145,14)};QUEST=[(20,9),(75,3),(96,3)];BRICK=[(21,9)]+[(x,7) for x in range(120,124)];FLIP=[(x,7) for x in range(130,134)]
DOOR=rects((66,1,67,4),(106,11,107,12),(118,9,119,12),(138,9,139,12),(156,5,157,8),(174,1,175,4));FLAG=rects((126,11,127,12))
objs=beam|face|set(COIN)|set(RED)|big|WHITE|set(QUEST)|set(BRICK)|set(FLIP)|{(120,6)}|FLAG
solid={(x,y) for y in range(15) for x in range(188) if G[y,x]>27 and abs(m[y,x,0]-m[y,x,1])<14}-objs-DOOR|rects((0,0,8,3),(20,0,27,2))
solid-=rects((180,0,187,4),(176,1,183,3),(158,5,169,5),(138,1,140,3))
black={(x,y) for y in range(15) for x in range(208) if no[y*16:y*16+16,x*16:x*16+16].mean()>.04}
# the video stops in the shaft at column 184: a plain floor leads on to the goal
ext=rects((188,0,207,14))
def off(cx,cy):
    L=[]
    for i,x in P.items():
        px=5+cx*16-x
        if 10<=px<=350:
            a=cut(i,cx,cy,4,1);y=((a[...,0]>150)&(a[...,2]<120)).sum()+((a[...,0]>100)&(a[...,1]<80)&(a[...,0]>a[...,2]+45)).sum()
            if y<3:L.append(a)
    return np.median(np.stack(L[:40]),0) if len(L)>2 else None
O={}
for x,y,_ in SLOW+FAST:
    o=off(x,y);O[x,y]=o if o is not None else O[176,8]
WB=A[9*16:160,22*16:23*16].copy();emit=rects(*[(x-1,y,x+4,y) for x,y,_ in SLOW+FAST])|rects((158,5,169,5))
heal(A,(objs-beam)|black|rects((163,5,165,5)),bad=ext|beam|DOOR|emit)
for (x,y),o in O.items():A[y*16:y*16+16,x*16:x*16+64]=o
C=lambda x,y:A[y*16:y*16+16,x*16:x*16+16].copy()
def put(x,y,t):A[y*16:y*16+16,x*16:x*16+16]=t
rock,floor,bg=C(3,13),C(20,13),[C(x,7) for x in(17,18,23,24)]
for x in range(188,208):
    for y in range(15):put(x,y,C(6+(x-188)%12,min(y,2)) if y<9 else C(5+(x-188)%4,4) if y==9 else bg[x%4] if y<14 else floor)
for x in range(184,188):put(x,14,floor);[put(x,y,bg[x%4]) for y in range(10,14)]
solid|=rects((188,0,207,9),(184,14,207,14))
def fx(i,cx,cy,w,h,ref,thr=60):
    a=cut(i,cx,cy,w,h);d=np.abs(a-ref).sum(2)>thr;d=nd.binary_closing(np.pad(d,3),np.ones((3,3)))[3:-3,3:-3];lb,n=nd.label(d,np.ones((3,3)));k=nd.sum(d,lb,range(1,n+1)) if n else [];d&=np.isin(lb,[j+1 for j,v in enumerate(k) if v>5]);return np.dstack([a,d*255.])
def build():
    a=Area(A,solid,theme='Futuristic',dy=1,pages=13,MaxHP=6,InitialHP=3,AbilityFlag=0x12b3);a.solid|={(x,-1) for x in range(208)};a.scenery()
    on=[fx(i,28,9,4,1,O[28,9]) for i in(118,119,120,121)];wr=[fx(i,28,9,4,1,O[28,9]) for i in(158,)]
    safe=dict(Behavior=0,AbleToFlip=False,CanBeEaten=False,OnStomp=1,OnHitSpinJump=1,OnHitFireBall=3,OnHitIceBall=2,OnHitBoomerang=3,OnHitShell=3,OnHitObject=3,CanInteractWithEnemies=False)
    a.art('Beam_none',np.zeros((16,64,4)));a.art('Beam_warn',wr[0])
    for n,(o,w,l) in dict(Slow=(132,102,126),Fast=(36,102,62)).items():
        calm=dict(safe,CanHurtPlayer=False,OnStomp=0,OnHitSpinJump=0,HitBoxWidth=2,HitBoxHeight=2,TransformCondition=2)
        a.kind(n+'Off',['Beam_none'],TransformConditionValue=float(o),TransformID=n+'Warn',**calm);a.kind(n+'Warn',['Beam_warn','Beam_warn','Beam_none'],delay=17,TransformConditionValue=float(w),TransformID=n+'On',**calm)
        a.kind(n+'On',[a.art(f'Beam_on{k}',p) for k,p in enumerate(on)],delay=5,HitBoxWidth=56,HitBoxHeight=8,CanHurtPlayer=True,TransformCondition=2,TransformConditionValue=float(l),TransformID=n+'Off',**safe)
    for L,n in((SLOW,'Slow'),(FAST,'Fast')):
        for x,y,ph in L:a.enemy(n+('On' if ph else 'Off'),x*16+32,y*16+16)
    f=[fx(i,56,5,2,2,A[80:112,56*16:58*16],70) for i in(290,291,292,293)];a.kind('ElectricFace',[tidy(q) for q in f],delay=5,HitBoxWidth=22,HitBoxHeight=22,CanHurtPlayer=True,**safe)
    for x,y in FACE:a.enemy('ElectricFace',x*16+16,y*16+32)
    a.item(2001,*COIN);a.item(2024,*RED);[a.item(t,c) for c,t in BIG.items()]
    a.tile(64,*WHITE);a.tile(2,*QUEST);a.tile(1,*BRICK,(148,11),(149,11),(167,7),(168,7));a.tile(152,*FLIP);a.item(2002,(120,6))
    a.obj(6018,126*16+8,13*16);a.obj(6029,200*16,14*16);a.obj(6032,192*16,14*16,NpcType=0,Message='This is a rebuild of Futuristic Frenzy, made from a video. The way from here to the goal was never shown.')
    a.mapobj(1003,4,8);return a
if __name__=='__main__':
    theme('Futuristic',(18,20,28),tiles={64:WB});print(view(A,solid,out='m.png',x0=100,gain=2,cols=54));a=build();f=write('Futuristic Frenzy (recreation)','TheLBcats (recreated from neoarc\'s 2025 showcase)',[a],[(70,140)])
    o=Image.new('RGB',(900,200),(90,90,120));k=0
    for n,p in a.tex.items():
        if not n.startswith('Scen'):i=Image.fromarray(np.clip(p,0,255).astype(np.uint8)).resize((p.shape[1]*3,p.shape[0]*3),0);o.paste(i,(k%4*210+4,k//4*56),i) if 'Beam' in n else o.paste(i,((k-6)*110,90),i);k+=1
    o.save(R+'m2.png')
