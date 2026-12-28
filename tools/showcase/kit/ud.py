"""ud.py: Until Death Do Us Part (TheLBcats), rebuilt from the video "4 SMB3 Levels". Art: udstitch.py, udart.py, udfix.py, udbones.py.
Two rooms, both four screens tall. Heart mode: the graves with a heart tell a joke, blow up (one heart) and open the way down."""
import sys,os,json;sys.path[:0]=['C:/mvr_video/work/kit']
import numpy as np
from PIL import Image
from kb import Area,rects,write,SOLID,SEMI
import ec,udfix as U
from ec import S3,DZ,OUT
D='C:/mvr_video/yt/ud/';SKY=dict(Graveyard=(34,41,48),Crypt=(10,7,43));TH={k:'Death'+k+'Stage' for k in SKY};BRICK=1;SPK=66
img=lambda n:np.asarray(Image.open(D+f'art/{n}.png').convert('RGBA')).astype(np.float32);c=lambda x,y,x1=None,y1=None:(slice(y*16,((y if y1 is None else y1)+1)*16),slice(x*16,((x if x1 is None else x1)+1)*16))
A={k:img(k+'_') for k in'mn'};GR=img('grave')
def themes():
    T=np.asarray(Image.open(S3+'TileCastle.png').convert('RGBA')).copy();t=lambda i:(slice(i//16*16,i//16*16+16),slice(i%16*16,i%16*16+16))
    for i in(SOLID,SEMI,SPK,11,12,13,14,15,27,28,29,30,31,46,47):T[t(i)]=0;T[i//16*16+15,i%16*16+8]=(60,40,30,40)
    b=np.zeros((16,16,4),np.uint8);b[...]=(255,170,62,255);b[0]=b[:,0]=(255,214,142,255);b[15]=b[:,15]=(173,92,24,255);b[0,15]=b[15,0]=(224,140,50,255);T[t(BRICK)]=b          # the plain orange block of the video
    M=np.asarray(Image.open(S3+'MapObject.png').convert('RGBA'))
    base={k:'' for k in('BGM','BulletSprite','DisplayName','EffectSprite','EnemySprite','HelmetSprite','HudSprite','ItemSprite','LiquidSprite','MapObjectSprite','NPCSprite','PipeSprite','TileSprite','VehicleSprite','CrateSprite')}
    th=[dict(base,Name=TH[k],DisplayName=f'Until Death {k} (one stage)',Background='',BgColor=TH[k],DisplayOrder=90,StageOnly=True,Environment=0,FixBumpyGroundContactPoints=True,Layers='') for k in SKY]
    j={"_credit":"Recovered from TheLBcats' video '4 SMB3 Levels' (tools/showcase).","GameThemeDefinitions":{"BgColorDefinition":[dict(Name=TH[k],Color=s[0]<<16|s[1]<<8|s[2]) for k,s in SKY.items()],"ThemeDefinition":th}}
    for B in(DZ,OUT):
        os.makedirs(B+'Sprite',exist_ok=True);os.makedirs(B+'ThemeAddOns',exist_ok=True)
        for n in TH.values():Image.fromarray(T).save(B+f'Sprite/Tile{n}.png')
        json.dump(j,open(B+'ThemeAddOns/UntilDeath.json','w'),indent=1)
class Room(ec.Room):
    def __init__(s,k,n,name):
        a=A[n].copy()
        for x,y in U.ORANGE[n]:a[c(x,y)]=(0,0,0,255)                                          # the blocks themselves are tiles
        so=U.solid(n)-U.ORANGE[n]-({(12,48),(13,48)} if n=='m' else set())
        W=a.shape[1]//16;P=-(-W//16)
        if W<P*16:                                                                              # rock to the end of the last screen
            q=np.zeros((a.shape[0],P*256,4),np.float32);q[...,3]=255;r=U.I['m'][28*16:30*16,:32];q[...,:3]=np.tile(r,(q.shape[0]//32,P*8,1));q[:,:W*16]=a;a=q;so|=rects((W,0,P*16-1,63))
        Area.__init__(s,a,so,U.SEMI[n],theme='Death'+k,name=name,env=0,dy=0,pages=P,vpages=4,GameTheme='SMB3',AbilityFlag=0x12f3,InitialHP=1,MaxHP=2)
        s.tile(BRICK,*sorted(U.ORANGE[n]));s.tile(SPK,*sorted(U.SPIKE[n]));s.grave=s.art('Heart Grave',GR);s.scenery()
    def joke(s,x,feet,t,**k):s.obj(6052,x*16,feet*16,PixelArtID='Heart Grave',Message=t,Trigger=1,ActionAfterEvent=3,**k)
    def giant(s,x,feet,d=1):
        if 'Giant Dry Bones' not in s.tpl:
            W=[img('g0'),img('g1')];Q=[img('g2')];k=dict(Behavior=2,WalkStyle=1,WalkSpeed=.5,CanHurtPlayer=True,OnStomp=4,OnHitSpinJump=4,OnHitFireBall=3,OnHitIceBall=2,OnHitShell=3,CanBeEaten=False,MVR_SoundHit='Pressed')
            s.kind('Giant Dry Bones',W,12,HitBoxWidth=24,HitBoxHeight=48,HP=200,TransformCondition=1,TransformConditionValue=100.,TransformID='Giant Dry Bones Crouch',**k)
            s.kind('Giant Dry Bones Crouch',Q,12,HitBoxWidth=26,HitBoxHeight=32,HP=99999,TransformCondition=2,TransformConditionValue=20.,TransformID='Giant Dry Bones',**dict(k,WalkSpeed=.3))
        s.enemy('Giant Dry Bones',x*16,feet*16,Direction=d)
    def bones(s,*P):
        for x,y in P:s.enemy(3025,x*16,y*16)
    def heart(s,*C):                                                                          # they float where they are put, as in the video
        for q in C:s.item(2041,q);s.it[-1]['MVRStill']=True
    def text(s,x,y,t,scale=1,color=0x9494CC):s.ev.append(dict(Type=6009,X=x*16.,Y=y*16.,Text=t,Scale=scale,Color=color,Shadow=True))
def vine(r,x,y,n):r.item(2017,(x,y));r.it[-1]['Length']=n
def upper():
    r=Room('Graveyard','m',None);r.mapobj(1003,2,12);r.obj(6039,13*16,13*16,Width=26,Height=13);r.text(5.3,2.6,'Until Death',2);r.text(5.3,4.2,'Do Us Part',2);r.text(5.3,6,'By: TheLBcats')
    r.joke(24,7,'Knock on the heart. Every grave here knows a joke, and every joke is a blast!');r.coins((14,6),(15,5),(16,5),(17,5));r.heart((21,5))
    r.heart((21,37));r.joke(2,26,'Why did the skeleton go to the party alone?\\n\\nBecause he had no-body to go with!');r.giant(8,26,0)
    r.coins((1,18),(2,18),(3,18),(1,19),(2,19),(3,19),(6,35),(7,35),(4,39),(5,39));r.tile(176,(7,16));r.tile(178,(12,48),(13,48));r.obj(6008,6.5*16,34*16)
    r.bones((17,26),(18,62),(8,62));r.heart((20,52));r.joke(13,55,'Why do skeletons hate vines?\\n\\nBecause they always get tangled up in their bones!');vine(r,12,55,38);vine(r,13,55,38)
    r.pipe(12,16,4,PipeType=4,StageName='Sub1',ExitIndex=1);return r
def lower():
    r=Room('Crypt','n','Sub1');r.pipe(12,22,4,UseAsExitIndex=1);r.obj(6018,14.5*16,32*16)
    r.coins((29,27),(30,27),(38,29),(39,29),(42,25),(43,25),(44,25),(64,28),(65,28),(63,40),(64,40),(69,42),(70,42),(60,58),(61,58),(34,54),(35,54),(38,54),(39,54));r.heart((73,26),(47,44),(66,41),(99,54),(75,55),(47,59))
    r.joke(3.5,29,"Why did the skeleton refuse to go bungee jumping?\\n\\nBecause he didn't have the guts... or the spine... or the bones... and he definitely didn't want to take the plunge onto the spikes below!")
    r.joke(38.5,47,"Why do cemeteries have fences around them?\\n\\nBecause people are dying to get in!")
    r.joke(91,47,"Why do skeletons make bad liars?\\n\\nBecause you can see right through them!");r.joke(91,61,"Knock, knock.\\nWho's there?\\nBoo.\\nBoo who?\\nDon't cry, it's just me, a friendly skeleton!")
    r.joke(65.5,56,"What did one skeleton say to the other skeleton?\\n\\n\\\"You're dead to me\\\"\\n\\nBtw I hope you make this or else you will go all the way back to checkpoint :)")
    r.joke(4,59,"I do not have any more cringy skeleton jokes to copy paste from ChatGPT...\\n\\nClimb up. You made it!");vine(r,3,59,45)
    r.bones((20,32),(37,32),(56,32),(30,46),(95,47),(87,62),(95,62));r.giant(46,47,1);r.giant(59,47,1);r.giant(70,62,1);r.giant(36,62,1)
    r.obj(6028,14*16,13*16);return r
if __name__=='__main__':
    themes();L=(upper,lower);S=[(2*16,12*16),(13*16,24*16)]
    for i,f in enumerate(L):b=f();b.name=None;write('ud%d'%i,'test',[b],[S[i]],out='C:/mvr_video/work/ud%d.sfmb_map'%i)
    write('Until Death Do Us Part (recreation)',"TheLBcats (recreated from the author's own video)",[f() for f in L],S,time=900)
