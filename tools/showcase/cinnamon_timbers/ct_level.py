"""write the Cinnamon Timbers level (Revival / Demo 2.1 file) from the recovered layout and pieces"""
import numpy as np,pickle,base64,zlib,msgpack,ct_layout as L
OUT='C:/mvr_video/out/levels/Cinnamon Timbers.sfmb_map'
A=dict(pickle.load(open('kit_final.pkl','rb'))['art']);A['canopy']=np.load('canopy.npz')['p']
# places on the map: x, y of the drawing's top left corner (video pixels), flipped H, V
PLACES=dict(canopy=[(31,-18,1,0),(927,-34,0,0),(1423,-18,0,0),(1599,-34,0,0),(1871,-34,0,0),(1999,-2,0,0),(2111,-34,0,0),(2271,-34,1,0),(1503,194,1,1),(2127,226,1,1),(2415,194,0,1)],
cluster=[(13,32,1,0),(332,-32,0,0),(509,0,1,0),(757,0,1,0),(1196,0,0,0),(2573,0,1,0),(517,174,1,1),(1925,174,1,1)],
bush=[(253,0,0,1),(367,211,1,0),(989,211,0,0),(1741,211,0,0)],
swirl=[(108,171,0,1),(444,0,0,0),(698,-16,1,0),(828,0,0,0),(1308,0,0,0),(1772,0,0,0),(1818,-32,1,0),(170,203,1,1),(2282,187,1,1),(2668,171,0,1)],
curl=[(1357,0,0,0),(461,207,1,1),(941,207,1,1),(2093,207,1,1)],
flower=[(46,128,0,0),(246,64,0,0),(430,192,0,0),(476,160,1,0),(588,192,1,0),(780,64,1,0),(844,192,1,0),(876,0,1,0),(926,128,0,0),(1004,128,1,0),(1078,192,0,0),(1198,96,0,0),(1422,192,0,0),(1582,128,0,0)],
plant=[(1161,176,0,0),(2425,176,0,0)],fence=[(990,184,0,0)],sign=[(187,171,0,0),(1027,107,0,0)])
P2=pickle.load(open('places2.pkl','rb'));PLACES.update({k:v for k,v in P2.items() if k in('canopy','cluster','swirl','curl','bush')});z=np.load('canopy1.npz');A['canopy']=z['p'];A['cluster']=np.load('cluster1.npz')['p']
BACK={'fence','plant','sign'}                          # behind the characters; the rest hangs in front
PLACES['canopy']=[c for c in PLACES['canopy'] if c[:2] not in((95,-10),(1567,202))]+[(-27,-2,0,0)]        # the last one: the first tiles are under the HUD in the video, bark all over
_V=np.asarray(__import__('PIL.Image',fromlist=['x']).open('sharp_world.png')).astype(int);_FL=np.array([190,98,53])
def side(x,y,fx,fy,s,w=None):                                 # does this copy's straight side stand free in the video?
    h=A['canopy'].shape[0];w=w or A['canopy'].shape[1];c=x+w+2 if s=='r' else x-3;rows=range(0,max(1,min(240,y+h)-30)) if not fy else range(max(0,y)+30,240)
    r=[np.abs(_V[q,c]-_FL).sum()>60 for q in rows if 0<=c<_V.shape[1]];return len(r)>0 and np.mean(r)>.5
Wd=np.load('canopy0.npz')['p']
def outlined(l,r,base='canopy',R=15):
    p=A[base].copy();b=lambda col:np.where(p[:,col,3]>0)[0].max()+1
                                                       # a free end is round, like every end the video shows
    for on,cols in((l,range(R)),(r,range(p.shape[1]-1,p.shape[1]-1-R,-1))):
        if not on:continue
        for k,x in enumerate(cols):
            cut=int(round(R-(R*R-(R-1-k)**2)**.5));e=b(x)-cut;p[e:,x]=0;p[max(0,e-2-(3 if k<3 else 0)):e,x,:3]=(18,13,11)
    return p
_c=PLACES.pop('canopy');_c.insert(1,(98,-18,1,0));_c.append((1570,210,1,1))        # behind their neighbours: only the last two lobes show
PLACES['flower'].append((1612,32,1,0))
_l=[]
for c in _c:                   # some treetops keep two more lobes on their left: take the wide piece where the video agrees
    d=Wd.shape[1]-A['canopy'].shape[1];q=Wd[:,:d];n,X='canopy',c[0]
    if c[2]:q=q[:,::-1];xx=c[0]+A['canopy'].shape[1]
    else:xx=c[0]-d
    if c[3]:q=q[::-1]
    a0,a1=max(0,-c[1]),min(q.shape[0],240-c[1]);x0,x1=max(0,-xx),min(d,_V.shape[1]-xx)
    if x1-x0>d//2:
        m_=q[a0:a1,x0:x1,3]>0;e_=np.abs(q[a0:a1,x0:x1,:3]-_V[c[1]+a0:c[1]+a1,xx+x0:xx+x1]).sum(2);fit=(e_[m_]<(90 if 1660<xx<2240 else 64)).mean()
        if fit>.72 or c[:2]in((98,-18),(1570,210)):n,X='canopyw',min(xx,c[0])
    _l.append((n,X)+tuple(c[1:]))
A['canopyw']=Wd
def shape(c):
    q=A[c[0]][...,3]>0;q=q[:,::-1]if c[3]else q;return q[::-1]if c[4]else q
def free(i,right):                                     # no other treetop goes on where this one ends
    n,x,y,fx,fy=_l[i];q=shape(_l[i]);col=q.shape[1]-2 if right else 1;e=np.where(q[:,col])[0];rows=range(e.min(),e.min()+10)if fy else range(e.max()-9,e.max()+1);cx=x+(q.shape[1]+2 if right else -3);got=0
    for r in rows:
        for k,o in enumerate(_l):
            if k==i:continue
            s_=shape(o);a,b=y+r-o[2],cx-o[1]
            if 0<=a<s_.shape[0] and 0<=b<s_.shape[1] and s_[a,b]:got+=1;break
    return got<5
for i,c in enumerate(_l):
    l,r=free(i,False),free(i,True)
    if c[3]:l,r=r,l            # the picture is drawn mirrored
    n=c[0]+('_'if l or r else'')+'l'*int(l)+'r'*int(r)
    if n not in A:A[n]=outlined(l,r,c[0],9)
    PLACES.setdefault(n,[]).append(c[1:])
LEAF=__import__('pickle').load(open('leaf.pkl','rb'))              # five tilts, cut from the video
SWAY='flat,midL,left,left,midL,flat,midR,right,right,midR'          # one swing: 2 * pi * 40 ticks = 10 pictures of 25
LEAFT=dict(ID='Leaf',Behavior=3,FlyStyle=2,FlyAngle=270.0,FlySpeed=0.8,FlyWaveFrequency=40.0,FlyWaveAmount=60.0,HitBoxWidth=8,HitBoxHeight=6,CanHurtPlayer=False,AbleToFlip=False,CanBeEaten=False,
    PixelArtID=','.join('Leaf_'+q for q in SWAY.split(',')),PixelArtDelay=25,OnHitFireBall=3,OnHitIceBall=2,OnHitBoomerang=3,OnHitShell=3,OnHitObject=3)
LEAVES=[(400,20),(520,4),(600,8),(650,40),(700,4),(1236,20),(1384,20)]   # where the video shows one coming down (px), start height is ours
DY=0                           # the screen shows rows 0-14 of the level's 16
PAGES=12;W=PAGES*16
def pic(n,p):
    q=np.clip(p+.5,0,255).astype(np.uint8);q[q[...,3]<128]=0;return dict(ID=n,Width=q.shape[1],Height=q.shape[0],DataType='ZippedBase64',Data=base64.b64encode(zlib.compress(q[::-1].tobytes(),9)).decode())
def build(places=PLACES,out=OUT):
    t=np.zeros((16,W),np.uint16)
    for x,y in L.g:t[y,x]=121
    t[15]=t[14];t[0,176:]=121;t[13:,172:]=121                                                # not in the video: plain ground to the end
    for (x,y),k in L.blocks.items():t[y,x]={'?':2,'flip':152,'smile':102,'hid':3}[k]
    for a,b in L.marimba:
        for x in range(a,b+1):t[13,x]=256
    mo=[dict(Type=1003,X=5,Y=12)]
    for k,x,w,top,body in L.semi:mo.append(dict(Type=1021,X=x,Y=top,Width=w,Height=16-top,SubType=1,IsBodyPartOnly=bool(body)))
    for x,y,w,h in L.solid:mo.append(dict(Type=1027,X=x,Y=y,Width=w,Height=h,SubType=1))
    mo.append(dict(Type=1001,X=160,Y=13))
    ev=[]
    for x,y,w,h in L.crates:ev.append(dict(Type=6065,X=x*16.0+w*8,Y=(y+h)*16.0+DY,Width=w,Height=h,SubType=1,DamageState=2))  # one hit in the video; 2 is the weakest state 2.1 has
    for n,l in sorted(places.items(),key=lambda q:['fence','plant','sign','cluster','bush','canopy','swirl','curl','flower'].index('canopy' if q[0].startswith('canopy') else q[0])):
        h,w=A[n].shape[:2]
        for x,y,fx,fy in reversed(l):              # the list goes from the top copy down
            e=dict(Type=6040,X=float(x+w/2),Y=float(y+h+DY),PixelArtID=n,Scale=1,IsFront=n not in BACK)
            if fx:e['FlipH']=True
            if fy:e['FlipV']=True
            ev.append(e)
    ev.append(dict(Type=6032,X=161*16.0,Y=7*16.0+DY,NpcType=0,Message='This is a rebuild of Cinnamon Timbers, made from a video. The way from here to the goal was never shown.'))
    ev.append(dict(Type=6029,X=186*16.0,Y=13*16.0+DY))
    en=[dict(Type=3001,X=41*16.0,Y=13*16.0+DY),dict(Type=3001,X=52*16.0,Y=9*16.0+DY),dict(Type=3001,X=55*16.0,Y=13*16.0+DY),dict(Type=3001,X=164*16.0+8,Y=5*16.0+DY),dict(Type=3004,X=25*16.0,Y=13*16.0+DY,PowerUp=True,IsEmptyShell=True)]
    for x,y in((92,3),(110,9),(136,11),(155,6)):en.append(dict(Type=3002,X=x*16.0+8,Y=y*16.0+DY,Winged=True))
    for x,y in LEAVES:en.append(dict(LEAFT,Type=3068,TemplateID='Leaf',X=float(x),Y=float(y+DY)));en[-1].pop('ID')
    it=[]
    for ty,l in((2024,L.keycoins),(2028,L.clocks),(2001,L.coins)):it+=[dict(Type=ty,Index=y*W+x) for x,y in l]
    d=dict(Version="Neoarc's Mario Map v2.4",Title='Cinnamon Timbers (recreation)',Creator="TheLBcats (recreated from neoarc's 2025 showcase)",GameTheme='YoshiIsland',Theme='Cinnamon',BackgroundColor=-9893107,
        MaxPage=PAGES,MaxVerticalPage=1,RandomSeed=47,TileData=base64.b64encode(zlib.compress(t.astype('<u2').tobytes(),9)).decode(),Item=it,Enemy=en,EventObject=ev,MapObject=mo,Vehicle=None,Helmet=None,SubStage=None,CustomEnemyTemplate=[LEAFT],
        Texture=[pic(n,A[n]) for n in places]+[pic('Leaf_'+n,q) for n,q in LEAF.items()],Design=dict(Camera=dict(X=0.0,Y=0.0),PlayBot=dict(X=88.0,Y=207.0)),NextStageName='',CanGoBack=True,InitialShape=-1,Environment=0,AbilityFlag=0x2b3)  # the original editor's "SFMB" preset: the video shows the item box and the ground pound, no wall slide
    open(out,'wb').write(b"Neoarc's bJson v0.1|"+msgpack.packb(d));return d
if __name__=='__main__':d=build();print(len(d['EventObject']),'objects',len(d['Item']),'items')
