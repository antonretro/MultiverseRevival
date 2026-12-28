"""pack.py: a real theme for the editor out of a rebuilt stage: its ground (all joined shapes), platforms, plants and far background.
Every ground shape is the picture the author's stage shows most often for that shape; a shape the stage never shows is put together
from the halves or quarters that it does show."""
import sys,json,collections;sys.path[:0]=['C:/mvr_video/work/kit','C:/mvr_2/tools/showcase']
import numpy as np
from PIL import Image
from autotile import P1,P2,BASE
OUT='C:/mvr_video/out/SMW/';SM='C:/mvr_video/dz/Resources/GameThemes/SMW/'
SRC=''                                                                             # the style's own sheets, when they are not in SM (SMB3)
C3=[(-1,-1),(0,-1),(1,-1),(-1,0),(0,0),(1,0),(-1,1),(0,1),(1,1)];C5=[(-1,-1),(0,-1),(1,-1),(-2,0),(-1,0),(0,0),(1,0),(2,0),(-1,1),(0,1),(1,1)]
def rules():
    R=collections.defaultdict(list)
    for p,i in P1:R[i].append(dict(zip(C3,p)))
    for p,i in P2:R[i].append(dict(zip(C5,p)))
    R[246].append({c:1 for c in C3});return R
def cut(a,x,y):return a[y*16:y*16+16,x*16:x*16+16]
def common(L):
    """the picture that most of the list look like"""
    if len(L)>90:L=[L[i] for i in np.linspace(0,len(L)-1,90).astype(int)]
    A=np.stack(L).astype(np.float32).reshape(len(L),-1);D=np.abs(A[:,None]-A[None]).mean(2);near=(D<6).sum(1);return L[int(np.argmax(near-D.mean(1)/500))]
def ground(areas,edge=None):
    """areas: finished kb.Areas (after scenery()); edge(pixels) -> mask: an open side of a good piece shows this (the grass)"""
    N={};C={};T={};how={};side={(0,-1):np.s_[:5],(0,1):np.s_[-5:],(-1,0):np.s_[:,:5],(1,0):np.s_[:,-5:],(-1,-1):np.s_[:4,:4],(1,-1):np.s_[:4,-4:],(-1,1):np.s_[-4:,:4],(1,1):np.s_[-4:,-4:]}
    for k,area in enumerate(areas):
        S=area.solid;W,H=area.w,area.h-1;al=getattr(area,'al',None);g=lambda x,y:0<=x<W and (x,min(max(y,0),H-1)) in S
        for x,y in S:
            if not(1<x<W-2 and 0<y<H-1) or (x,y) in area.tiles or (al is not None and cut(al,x,y).min()<.5):continue
            n={d:g(x+d[0],y+d[1]) for d in set(C3+C5)};t=cut(area.A,x,y)
            if edge is not None:
                e=edge(t);ok=all(e[side[d]].mean()>.2 for d in side if not n[d] and (0 in d or n[d[0],0] and n[0,d[1]]))
                if not ok or (all(n[d] for d in C3) and e.any()):continue
            N[k,x,y]=n;C[k,x,y]=t
    cells=list(N);a=None;cutc=lambda c:C[c]
    state=lambda n,sx,sy:(n[sx,0],n[0,sy],n[sx,sy] if n[sx,0] and n[0,sy] else False)
    Q={(sx,sy):collections.defaultdict(list) for sx in(-1,1) for sy in(-1,1)}
    for c in cells:
        for q in Q:Q[q][state(N[c],*q)].append(c)
    sub=lambda t,sx,sy:t[0 if sy<0 else 8:8 if sy<0 else 16,0 if sx<0 else 8:8 if sx<0 else 16]
    for i,R in rules().items():
        hit=[c for c in cells if any(all(v==2 or (v==1)==N[c][d] for d,v in r.items() if d!=(0,0)) for r in R)]
        if len(hit)>1 or hit and i!=246:T[i]=common([cutc(c) for c in hit]);how[i]=len(hit);continue
        n={d:True for d in C3};n.update({d:v==1 for d,v in R[0].items() if v!=2});t=np.zeros((16,16,3),np.float32);how[i]=0
        for sx in(-1,1):
            for sy in(-1,1):
                k=state(n,sx,sy);L=Q[sx,sy].get(k)
                if not L:                                    # never seen: a corner is the two edges, the brighter one on top
                    e=[Q[sx,sy].get(q) for q in((k[0],True,True),(True,k[1],True))];e=[common([sub(cutc(c),sx,sy) for c in q]) for q in e if q];f=e[0] if e else T.get(246,np.zeros((16,16,3)))[:8,:8]
                    if len(e)>1:f=np.where(np.abs(e[1]-np.median(e[1].reshape(-1,3),0)).sum(2,keepdims=True)>60,e[1],f)
                else:f=common([sub(cutc(c),sx,sy) for c in L])
                sub(t,sx,sy)[:]=f
        T[i]=t
    for b,v in BASE.items():
        for q in(0,1,2):T[v+q]=T[b]
    T[196]=T[197]=T[198]=T[246]
    full=[C[c] for c in cells if all(N[c][d] for d in C3)];r=lambda t:np.concatenate([t[0],t[15],t[:,0],t[:,15]]).max(1);rare=[t for t in full if r(t).max()<=r(T[246]).max()+12 and t.max()>T[246].max()+25 and (t.max(2)>T[246].max()+25).sum()>14]
    if rare:T[198]=common(rare)
    T[121]=T[243];T[122]=T[244];T[123]=T[242];T[124]=T[243];return T,how
def dim(t,k,to=(0,0,0)):return t*k+np.array(to,np.float32)*(1-k)
def far(src,name,drift=0.,ratio=.5):
    """the far background the stage itself uses"""
    return dict(Name=name,AutoScrollH=float(drift),AutoScrollV=0.0,FixedTo=1,ScrollRatio=ratio,ScrollRatioY=1.0,UseSameScrollRatioForXY=False,pic=np.asarray(Image.open(OUT+f'Sprite/FarBackground{src}Stage.png').convert('RGBA')))
def make(name,area,shown,layers,bg,env=0,platform=None,extra={},edge=None,remake=None,order=42,sheet='TileOverworld',skin={},base={},**more):
    """platform: 3 pictures (left, middle, right) of a one-way ledge"""
    T,how=ground(area if isinstance(area,list) else [area],edge);T=remake(T) if remake else T;A=np.asarray(Image.open((SRC or SM+'Sprite/')+f'{sheet}.png').convert('RGBA')).copy()
    def put(i,p):
        p=np.clip(p,0,255);p=p if p.shape[2]==4 else np.dstack([p,np.full(p.shape[:2],255.)]);A[i//16*16:i//16*16+16,i%16*16:i%16*16+16]=p.astype(np.uint8)
    R=rules();clear={}
    for i,p in T.items():
        p=np.dstack([p[...,:3],np.full((16,16),255.)]);n={d:True for d in C3};n.update({d:v==1 for d,v in R[{122:244,123:242}.get(i,i)][0].items() if v!=2} if {122:244,123:242}.get(i,i) in R else {})
        for sx in(-1,1):
            for sy in(-1,1):
                if (n[sx,0] or n[0,sy]) and (n[sx,sy] or not(n[sx,0] and n[0,sy])):continue
                X,Y=(0 if sx<0 else 15),(0 if sy<0 else 15);c=p[Y,X,:3];todo=[(X,Y)];got=set()      # the sky outside a round corner
                while todo:
                    q=todo.pop()
                    if q in got or not(0<=q[0]<16 and 0<=q[1]<16) or np.abs(p[q[1],q[0],:3]-c).sum()>60:continue
                    got.add(q);todo+=[(q[0]+1,q[1]),(q[0]-1,q[1]),(q[0],q[1]+1),(q[0],q[1]-1)]
                if c.max()>28 and len(got)<14 and (edge is None or not edge(c[None,None]).any()):
                    for x,y in got:p[y,x,3]=0
        clear[i]=p[...,3:];put(i,p)
    W4=lambda t,i:np.dstack([t[...,:3],clear[i]]);body=T[246];P=platform or [T[242],T[243],T[244]];face=lambda t:dim(t,.62,bg)
    for r in((58,59,60),(61,62,63)):[put(i,W4(p,k) if p.shape[2]==3 else p) for i,p,k in zip(r,P,(242,243,244))]
    if platform is None or P[0].shape[2]==3:
        for r,(l,m,q) in {74:(245,246,247),90:(245,246,247),106:(248,249,250)}.items():[put(r+k,W4(face(T[i]),i)) for k,i in enumerate((l,m,q))]
        for k,i in enumerate((242,243,244)):put(58+k,W4(np.concatenate([T[i][:7],face(T[i])[7:]]),i))
        for k,i in enumerate((209,210,211)):put(61+k,W4(T[i],i))
    else:
        for r in(74,90,106):[put(r+k,np.dstack([face(body),np.full((16,16),0.)])) for k in range(3)]
    post=(lambda t:dim(t,.72,bg));l,r,one=T[186],T[187],T[213]                      # trunks and posts: the stage's own columns, a little darker
    for r0 in(22,38):put(r0,post(l));put(r0+1,post(r))
    for i in(54,70,77,78,79,93,94,95,109,110,111):put(i,post(one))
    for r0 in(71,87,103):put(r0,post(l));put(r0+1,post(body));put(r0+2,post(r))
    S3=[T[i] for i in(209,210,211)]                                                  # the coloured platforms: the stage's own ledge, tinted
    def tint(t,c):
        v=t.max(2,keepdims=True)/255.;q=v*np.array(c,np.float32);w=np.clip((v-.72)/.28,0,1)*.75;return np.where(v<.2,t,q*(1-w)+255*w)
    for r0,c in((35,(255,70,60)),(51,(255,205,60)),(67,(70,225,90)),(55,(70,225,90))):[put(r0+k,W4(tint(S3[k],c),209+k)) for k in range(3)]
    for i in(48,49,50):put(i,W4(T[208],208))
    for i in(32,33,34):put(i,np.zeros((16,16,4)))
    put(113,face(T[246]));put(114,face(T[243]))
    for i,p in extra.items():put(i,p)
    th={k:'' for k in('BGM','BulletSprite','EffectSprite','EnemySprite','HelmetSprite','HudSprite','ItemSprite','LiquidSprite','MapObjectSprite','NPCSprite','PipeSprite','TileSprite','VehicleSprite','CrateSprite')}
    th.update(Name=name,DisplayName=shown,Background='',BgColor=name,DisplayOrder=order,Environment=env,FixBumpyGroundContactPoints=True,Layers=','.join(l['Name'] for l in layers),**more)
    for k,pics in skin.items():                                      # {sheet: {frame: picture}}: the pack's own look for objects
        th[k+'Sprite']=k+name;I=np.asarray(Image.open((SRC or SM+'Sprite/')+f'{base.get(k,k)}.png').convert('RGBA')).copy();F=json.load(open((SRC or SM+'Sprite/')+f'{k}.sprite',encoding='utf-8-sig'))['Frames']
        for f,p in pics.items():x0,y0,x1,y1=map(int,F[f]['Rect'].split());I[y0:y1+1,x0:x1+1]=0;p=np.clip(p[:y1-y0+1,:x1-x0+1],0,255);I[y0:y0+p.shape[0],x0:x0+p.shape[1]]=p.astype(np.uint8)
        for B in(OUT,SM):Image.fromarray(I).save(B+f'Sprite/{k}{name}.png')
    d=dict(BgColorDefinition=[dict(Name=name,Color=int(bg[0])<<16|int(bg[1])<<8|int(bg[2]))],BgLayerDefinition=[{k:v for k,v in l.items() if k!='pic'} for l in layers],ThemeDefinition=[th])
    for B in(OUT,SM):
        Image.fromarray(A).save(B+f'Sprite/Tile{name}.png')
        for l in layers:
            if l.get('pic') is not None:Image.fromarray(np.clip(l['pic'],0,255).astype(np.uint8)).save(B+f'Sprite/FarBackground{l["Name"]}.png')
        json.dump({"_credit":f"{shown} theme: art by TheLBcats, from the author's own showcase video (tools/showcase).","GameThemeDefinitions":d},open(B+f'ThemeAddOns/{name}.json','w'),indent=1)
    seen=sum(1 for v in how.values() if v);print(f'{shown}: {seen} of {len(how)} ground shapes straight from the stage, {len(how)-seen} put together');return A
