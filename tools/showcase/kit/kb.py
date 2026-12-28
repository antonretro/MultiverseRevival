"""kb.py: a stitched video map becomes a playable level. The map is the scenery (pictures behind everything), the ground is see-through solid tiles,
and coins, blocks, pipes and creatures are real objects on top; what was drawn in the map at their place is healed from the cells around."""
import sys;sys.path.insert(0,'C:/mvr_video/work/kit')
import pixel
import numpy as np,base64,zlib,msgpack,json,os,shutil
from PIL import Image,ImageDraw
R='C:/mvr_video/work/';OUT='C:/mvr_video/out/';SM='C:/mvr_video/dz/Resources/GameThemes/SMW/'
PX=dict(Futuristic=dict(colours=48,near=3,gain=1.2),Caliente=dict(colours=72,near=3.6),Honeycomb=dict(colours=40,near=5),Glass=dict(colours=44,near=2.6),Emergency=dict(colours=56,near=3),PitOf100=dict(colours=32,near=3))  # pixel.py's settings per stage
SOLID,SEMI=25,59                                            # two ids kept as written by the game; the "Video" themes draw them see-through
def load(f,ox,oy,w,h):
    """map cut to whole tiles: (h*16, w*16, 3), and where it was never seen"""
    M=np.load(R+f) if f.endswith('.npy') else None
    if M is None:
        with np.load(R+f) as z:M=np.dstack([z['w'],z['c']])
    A=np.zeros((h*16,w*16,4),np.uint8);q=M[max(0,oy):,max(0,ox):][:h*16-max(0,-oy),:w*16-max(0,-ox)];y,x=max(0,-oy),max(0,-ox);A[y:y+q.shape[0],x:x+q.shape[1]]=q
    return A[...,:3].astype(np.float32),A[...,3]==0
def cellstat(A):
    h,w=A.shape[0]//16,A.shape[1]//16;c=A.reshape(h,16,w,16,3).transpose(0,2,1,3,4).reshape(h,w,256,3);return c.mean(2),c.std(2)
def heal(A,cells,bad=(),reach=6):
    """repaint cells with the nearby cell whose rim fits best; a cell in `cells` or `bad` is never a source"""
    h,w=A.shape[0]//16,A.shape[1]//16;todo=[c for c in dict.fromkeys(cells) if 0<=c[0]<w and 0<=c[1]<h];no=set(todo)|set(bad);left=set(todo)
    def rim(x,y):
        L=[]
        for dx,dy,mine,his in((-1,0,(slice(None),0),(slice(None),15)),(1,0,(slice(None),15),(slice(None),0)),(0,-1,(0,),(15,)),(0,1,(15,),(0,))):
            n=(x+dx,y+dy)
            if 0<=n[0]<w and 0<=n[1]<h and n not in left:L.append((mine,A[n[1]*16:n[1]*16+16,n[0]*16:n[0]*16+16][his]))
        return L
    while left:
        x,y=max(left,key=lambda c:len(rim(*c)));r=rim(x,y);best=None
        for d in(reach,reach*3,max(w,h)):
            for sy in range(max(0,y-d),min(h,y+d+1)):
                for sx in range(max(0,x-d),min(w,x+d+1)):
                    if (sx,sy) in no:continue
                    t=A[sy*16:sy*16+16,sx*16:sx*16+16];e=sum(np.abs(t[m]-o).mean() for m,o in r)+.35*(abs(sx-x)+2*abs(sy-y))
                    if best is None or e<best[0]:best=(e,t.copy())
            if best:break
        A[y*16:y*16+16,x*16:x*16+16]=best[1];left.discard((x,y))
def ledges(A,semi,healed):
    """a ledge that something stood in front of goes on: healed ledge cells copy the nearest seen one of their row"""
    for x,y in set(semi)&set(healed):
        L=[(abs(q-x),q) for q,r in semi if r==y and (q,r) not in healed]
        if L and min(L)[0]<9:q=min(L)[1];A[y*16:y*16+16,x*16:x*16+16]=A[y*16:y*16+16,q*16:q*16+16]
def rects(*L):return {(x,y) for x0,y0,x1,y1 in L for x in range(x0,x1+1) for y in range(y0,y1+1)}
def pic(n,p):
    q=np.clip(np.asarray(p,float)+.5,0,255).astype(np.uint8);q=np.dstack([q,np.full(q.shape[:2],255,np.uint8)]) if q.shape[2]==3 else q.copy();q[q[...,3]<(128 if q[...,3].max()>127 else 1)]=0
    return dict(ID=n,Width=q.shape[1],Height=q.shape[0],DataType='ZippedBase64',Data=base64.b64encode(zlib.compress(q[::-1].tobytes(),9)).decode())
class Area:
    def __init__(s,A,solid,semi=(),theme='Video',name=None,env=0,dy=0,pages=None,vpages=None,**kw):
        """dy=1: one row more below the picture (the game's camera never shows the lowest one), so that the stage is whole 16-row pages"""
        s.deep=A.shape[0]//16-1 if dy==1 and A.shape[0]//16%16==15 else None
        if s.deep is not None:A=np.concatenate([A,A[-16:]]);solid=set(solid)|{(x,y+1) for x,y in solid if y==s.deep};dy=0
        s.A,s.solid,s.semi,s.dy,s.name,s.theme,s.env,s.kw=A,set(solid),set(semi),dy,name,theme,env,kw;s.h=A.shape[0]//16+dy;s.w=A.shape[1]//16;s.it=[];s.en=[];s.ev=[];s.mo=[];s.tiles={};s.tex={};s.tpl={};s.pages=pages or -(-s.w//16);s.v=vpages or -(-s.h//16)
        assert s.h%16==0,s.h
    def art(s,n,p):s.tex[n]=p;return n
    def item(s,t,*cells):s.it+=[dict(Type=t,Index=(y+s.dy)*s.pages*16+x) for x,y in cells]
    def tile(s,t,*cells):
        for x,y in cells:
            s.tiles[x,y]=t
            if y==s.deep:s.tiles[x,y+1]={83:99,85:101}.get(t,t)
    def obj(s,t,x,y,**k):s.ev.append(dict(Type=t,X=float(x),Y=float(y+s.dy*16),**k))
    def mapobj(s,t,x,y,**k):s.mo.append(dict(Type=t,X=int(x),Y=int(y+s.dy),**k))
    def kind(s,n,frames,delay=8,**k):
        """a custom enemy; frames: pictures looking right"""
        ids=[]
        for i,f in enumerate(frames):ids.append(f if isinstance(f,str) else s.art(f'{n}_{i}',f))
        s.tpl[n]=dict(ID=n,PixelArtID=','.join(ids),PixelArtDelay=delay,**k)
    def enemy(s,n,x,y,**k):s.en.append(dict(Type=3068,TemplateID=n,X=float(x),Y=float(y+s.dy*16),**k) if isinstance(n,str) else dict(Type=n,X=float(x),Y=float(y+s.dy*16),**k))
    def scenery(s,cw=160,ch=128,alpha=None,after=None):
        H,W=s.A.shape[:2];k=dict(PX.get(s.theme,{}))
        if s.theme=='Futuristic':k['back']=[(x,y) for y in range(H//16) for x in range(W//16) if (x,y) not in s.solid and s.A[y*16:y*16+16,x*16:x*16+16].mean()<34 and s.A[y*16:y*16+16,x*16:x*16+16].min(2).max()<92]
        s.A,n=pixel.clean(s.A,**k);after and after(s.A);print(s.theme,s.name or '',n,'tiles')
        if alpha is not None and len(alpha)<H:alpha=np.concatenate([alpha,alpha[-16:]])
        s.al=alpha
        for y in range(0,H,ch):
            for x in range(0,W,cw):
                p=s.A[y:y+ch,x:x+cw]
                if alpha is not None:p=np.dstack([p,alpha[y:y+ch,x:x+cw]*255.])
                if alpha is not None and not p[...,3].any():continue
                n=s.art(f'Scenery_{x//cw}_{y//ch}',p);s.ev.insert(0,dict(Type=6040,X=float(x+p.shape[1]/2),Y=float(y+p.shape[0]+s.dy*16),PixelArtID=n,Scale=1,IsFront=False))
    def json(s,start):
        W=s.pages*16;H=s.v*16;t=np.zeros((H,W),np.uint16);d=s.dy
        for (x,y) in s.solid:
            if x<W and -d<=y<H-d:t[y+d,x]=SOLID
        for (x,y) in s.semi:t[y+d,x]=SEMI
        for (x,y),k in s.tiles.items():t[y+d,x]=k
        s.t=t;j=dict(Version="Neoarc's Mario Map v2.4",GameTheme='SMW',Theme=s.theme+'Stage',MaxPage=s.pages,MaxVerticalPage=s.v,RandomSeed=47,TileData=base64.b64encode(zlib.compress(t.astype('<u2').tobytes(),9)).decode(),
            Item=s.it or None,Enemy=s.en or None,EventObject=[dict(e) for e in s.ev] or None,MapObject=s.mo or None,Vehicle=None,Helmet=None,SubStage=None,Environment=s.env,InitialShape=-1,AbilityFlag=0x2b3,CanGoBack=True,
            Design=dict(Camera=dict(X=0.0,Y=float(max(0,(H-15)*16))),PlayBot=dict(X=float(start[0]),Y=float(start[1]+d*16))));j.update(s.kw)
        if s.name:j['Name']=s.name
        return j
def tidy(p):
    """thin bits of something else that stick out of a cut-out go"""
    from scipy import ndimage as nd
    m=p[...,3]>127;o=nd.binary_opening(np.pad(m,3),np.ones((3,3)))[3:-3,3:-3];p=p.copy();p[...,3]=np.where(m&nd.binary_dilation(o),255.,0);return p
def write(title,creator,areas,starts,time=500,out=None):
    J=[a.json(s) for a,s in zip(areas,starts)];tex={};tpl={}
    for a in areas:
        pre='' if a.name is None else a.name+'_';ren={}
        for n,p in a.tex.items():ren[n]=n if n not in tex or tex[n] is p else pre+n;tex[ren[n]]=p
        j=J[areas.index(a)]
        for o in j['EventObject'] or []:
            if o.get('PixelArtID') in ren:o['PixelArtID']=ren[o['PixelArtID']]
        for n,t in a.tpl.items():
            if n not in tpl:t=dict(t);t['PixelArtID']=','.join(ren.get(q,q) for q in t['PixelArtID'].split(','));tpl[n]=t
    m=J[0];m.update(Title=title,Creator=creator,NextStageName='',Time=time,Texture=[pic(n,p) for n,p in tex.items()],CustomEnemyTemplate=list(tpl.values()) or None,SubStage=J[1:] or None);import crisp;crisp.level(m)            # creatures: real pixel art, one small palette each
    f=out or OUT+'levels/'+title.replace(':','')+'.sfmb_map';open(f,'wb').write(b"Neoarc's bJson v0.1|"+msgpack.packb(m));print(title,'|',len(J),'areas',sum(len(j['EventObject'] or []) for j in J),'objects',sum(len(j['Enemy'] or []) for j in J),'enemies',len(tex),'pictures',os.path.getsize(f)//1024,'KB');return f
def pinkpipes(ids=(11,12,13,14,15,27,28,29,30,31,46,47)):
    """the style's green pipe tiles in the video's pink"""
    T=np.asarray(Image.open(SM+'Sprite/TileOverworld.png').convert('RGBA')).astype(float);o={}
    for i in ids:t=T[i//16*16:i//16*16+16,i%16*16:i%16*16+16].copy();lo=t[...,:3].min(2);s=t[...,:3].max(2)-lo;t[...,:3]=lo[...,None]+s[...,None]*np.array([.93,.12,.42]);o[i]=t
    return o
def theme(name,bg,sheet='TileOverworld',env=0,layer=None,ratio=.5,tiles={},drift=0.,moon=None,over=(),skin={},base={},fixed=1,pipes=None,**more):
    """add-on theme whose ground is see-through; everything else in the sheet stays the style's own"""
    label=name;name+='Stage'                                    # the level's look; the theme people pick is made by pack.py
    T=np.asarray(Image.open(SM+f'Sprite/{sheet}.png').convert('RGBA')).copy()
    for i in(SOLID,SEMI):T[i//16*16:i//16*16+16,i%16*16:i%16*16+16]=0
    T[SEMI//16*16+15,SEMI%16*16+8]=(60,40,30,40)              # one barely visible dot: the game swaps an empty one-way tile for its default ledge
    if tiles:
        from crisp import crisp
        tiles={i:crisp([np.dstack([np.clip(p[...,:3],0,255),p[...,3] if p.shape[2]==4 else np.full((16,16),255.)]).astype(np.uint8)])[0].astype(np.float32) for i,p in tiles.items()}
    if layer is not None:C,q=pixel.palette(np.clip(layer[...,:3],0,255),28);layer=np.dstack([pixel.snap(pixel.sharpen(np.clip(layer[...,:3],0,255),.4),C,q,10),layer[...,3]])
    for i,p in tiles.items():T[i//16*16:i//16*16+16,i%16*16:i%16*16+16]=np.clip(np.dstack([p[...,:3],p[...,3] if p.shape[2]==4 else np.full((16,16),255.)]),0,255).astype(np.uint8)
    th={k:'' for k in('BGM','BulletSprite','DisplayName','EffectSprite','EnemySprite','HelmetSprite','HudSprite','ItemSprite','LiquidSprite','MapObjectSprite','NPCSprite','PipeSprite','TileSprite','VehicleSprite','CrateSprite')}
    th.update(Name=name,Background='',BgColor=name,DisplayName=label+' (one stage)',DisplayOrder=90,StageOnly=True,Environment=env,FixBumpyGroundContactPoints=True,Layers=name if layer is not None else '',**more)
    d={"BgColorDefinition":[dict(Name=name,Color=bg[0]<<16|bg[1]<<8|bg[2])],"ThemeDefinition":[th]}
    if layer is not None:d["BgLayerDefinition"]=[dict(AutoScrollH=float(drift),AutoScrollV=0.0,FixedTo=fixed,Name=name,ScrollRatio=ratio,ScrollRatioY=1.0,UseSameScrollRatioForXY=False)]
    if moon:                                                         # this theme's key coins are little moons (the item sheet's own four turning frames)
        th['ItemSprite']='Item'+name;I=np.asarray(Image.open(SM+'Sprite/ItemOverworld.png').convert('RGBA')).copy()
        for f,p in zip(json.load(open(SM+'Sprite/Item.sprite',encoding='utf-8-sig'))['Frames'][0x12:0x16],moon):
            x0,y0,x1,y1=map(int,f['Rect'].split());I[y0:y1+1,x0:x1+1]=0;p=p[:y1-y0+1,:x1-x0+1];I[y0:y0+p.shape[0],x0:x0+p.shape[1]]=p
        for B in(OUT+'SMW/',SM):Image.fromarray(I).save(B+f'Sprite/Item{name}.png')
    for k,pics in skin.items():                                      # skin: {sheet: {frame: picture}}
        th[k+'Sprite']=k+name;I=np.asarray(Image.open(SM+f'Sprite/{base.get(k,k)}.png').convert('RGBA')).copy();R=json.load(open(SM+f'Sprite/{k}.sprite',encoding='utf-8-sig'))['Frames']
        for f,p in pics.items():x0,y0,x1,y1=map(int,R[f]['Rect'].split());I[y0:y1+1,x0:x1+1]=0;p=np.clip(p[:y1-y0+1,:x1-x0+1],0,255);I[y0:y0+p.shape[0],x0:x0+p.shape[1]]=p.astype(np.uint8)
        for B in(OUT+'SMW/',SM):Image.fromarray(I).save(B+f'Sprite/{k}{name}.png')
    if pipes:                                                        # pipes: {colour of the style's pipe sheet: this theme's colour}
        th['PipeSprite']=name;I=np.asarray(Image.open(SM+'Sprite/Pipe.png').convert('RGBA')).copy();R=I.copy()
        for c,e in pipes.items():I[(R[...,:3]==c).all(2)&(R[...,3]>0),:3]=e
        for B in(OUT+'SMW/',SM):Image.fromarray(I).save(B+f'Sprite/Pipe{name}.png')
    for n,p,q,h,v in over:                                           # over: (name, picture, scroll ratio, drift across, drift down)
        th['Layers']+=','+name+n;d['BgLayerDefinition'].append(dict(AutoScrollH=float(h),AutoScrollV=float(v),FixedTo=2,Name=name+n,ScrollRatio=q,ScrollRatioY=1.0,UseSameScrollRatioForXY=False))
        for B in(OUT+'SMW/',SM):Image.fromarray(np.clip(p,0,255).astype(np.uint8)).save(B+f'Sprite/FarBackground{name}{n}.png')
    for B in(OUT+'SMW/',SM):
        Image.fromarray(T).save(B+f'Sprite/Tile{name}.png')
        if layer is not None:Image.fromarray(np.clip(layer,0,255).astype(np.uint8)).save(B+f'Sprite/FarBackground{name}.png')
        json.dump({"_credit":"Recovered from neoarc's showcase video of 2025-02-03 (tools/showcase).","GameThemeDefinitions":d},open(B+f'ThemeAddOns/{name}.json','w'),indent=1)
def view(A,solid=(),semi=(),out='m.png',x0=0,x1=None,z=2,cols=50,gain=1.,marks={}):
    h,w=A.shape[0]//16,A.shape[1]//16;x1=x1 or w;n=-(-(x1-x0)//cols);o=Image.new('RGB',(cols*16*z,n*(h*16*z+10)));d=ImageDraw.Draw(o,'RGBA')
    for k in range(n):
        a=x0+k*cols;q=np.clip(A[:,a*16:min(x1,a+cols)*16]*gain,0,255).astype(np.uint8);o.paste(Image.fromarray(q).resize((q.shape[1]*z,q.shape[0]*z),0),(0,k*(h*16*z+10)))
        for x in range(a,min(x1,a+cols)):
            for y in range(h):
                X,Y=(x-a)*16*z,k*(h*16*z+10)+y*16*z;s=16*z
                if (x,y) in solid:d.rectangle((X,Y,X+s-1,Y+s-1),fill=(255,0,255,70),outline=(255,0,255,160))
                elif (x,y) in semi:d.rectangle((X,Y,X+s-1,Y+5),fill=(255,255,0,190))
                else:d.rectangle((X,Y,X+s,Y+s),outline=(0,200,200,50))
                if (x,y) in marks:d.text((X+4,Y+4),str(marks[x,y]),fill='white')
            d.text(((x-a)*16*z+2,k*(h*16*z+10)),str(x),fill='white')
        for y in range(0,h):d.text((0,k*(h*16*z+10)+y*16*z+10),str(y),fill='yellow')
    o.save(R+out);return o.size
