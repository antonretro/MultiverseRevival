"""udpack.py: themes for the editor (SMB3 style) out of TheLBcats' "4 SMB3 Levels": Crypt, Graveyard, Haunted Mansion, Castle Ruins; and a small level that shows each (packs-<name>.sfmb_map)"""
import sys,random;sys.path[:0]=['C:/mvr_video/work/kit']
import numpy as np
from PIL import Image
import pack,ec
from kb import Area,rects,write
pack.OUT,pack.SM,pack.SRC=ec.OUT,ec.DZ,ec.S3
full=lambda p:np.dstack([p[...,:3],np.full(p.shape[:2],255.)])
def layer(n,p,ratio=1.,drift=0.):return dict(Name=n,AutoScrollH=drift,AutoScrollV=0.,FixedTo=1,ScrollRatio=ratio,ScrollRatioY=1.,UseSameScrollRatioForXY=False,pic=p)
def crypt():
    import ud,udfix as U
    R=[ud.upper(),ud.lower()];A=[]
    for r,n in zip(R,'mn'):
        a=Area(U.I[n].copy(),{q for q in U.solid(n) if q not in U.ORANGE[n]},(),dy=0);a.al=(~dict(m=U.SKY_M,n=U.SKY_N)[n]).astype(np.float32);A.append(a)
    c=lambda n,x,y,x1=None,y1=None:U.I[n][y*16:((y1 or y)+1)*16,x*16:((x1 or x)+1)*16].copy()
    s=c('m',7,38)[:16];led=[full(s)]*3
    led=[np.dstack([s,np.where(np.arange(16)[:,None].repeat(16,1)<5,255.,0.)])]*3
    b=np.zeros((256,512,3),np.float32);q=c('n',28,36,41,43)                                        # the dark bricks on black, two patches and stray bones
    for x,y in((20,16),(276,120)):b[y:y+q.shape[0],x:x+q.shape[1]]=np.where(q.max(2,keepdims=True)<75,q,0)
    k=dict(platform=led,order=45,sheet='TileCastle')
    pack.make('Crypt',A,'Crypt',[layer('Crypt',full(b),.5)],(0,0,0),env=0,**k)
    g=np.zeros((256,512,4),np.float32);r=random.Random(3)
    for i in range(46):x,y=r.randrange(4,508),r.randrange(4,170);g[y,x]=(235,238,250,255);i%5 or g[y-1:y+2,x].__setitem__(slice(None),(200,205,225,255)) or g[y,x-1:x+2].__setitem__(slice(None),(200,205,225,255))
    pack.make('Graveyard',A,'Graveyard',[layer('Graveyard',g,.5)],(34,41,48),env=0,**k)
def ruled(top,line=(0,0,0),cap=16):
    """every shape of ground from three pictures: the body, the top (its own first `cap` rows) and a line around the open sides"""
    def f(T):
        body,tp=T[246].copy(),T[243].copy();out=dict(T)
        for i,R in pack.rules().items():
            n={d:True for d in pack.C3};n.update({d:v==1 for d,v in R[0].items() if v!=2});t=body.copy()
            if not n[0,-1]:t[:cap]=np.where(top(tp)[:cap,:,None],tp[:cap],body[:cap])
            if not n[-1,0]:t[:,0]=line
            if not n[1,0]:t[:,15]=line
            if not n[0,1]:t[15]=line
            for sx,x in((-1,0),(1,15)):
                if n[sx,0] and n[0,-1] and not n[sx,-1]:t[0,x]=line
            out[i]=t
        for b,v in pack.BASE.items():
            for q in(0,1,2):out[v+q]=out[b]
        out[196]=out[197]=out[198]=body;out[121]=out[243];out[122]=out[244];out[123]=out[242];out[124]=out[243];return out
    return f
def mansion():
    """checkered brick with the blue trim on its sides, in front of the wallpaper; and the same house at night, in the dark"""
    import ma
    M=np.clip(ma.house2().A,0,255).astype(np.float32)[...,:3];cut=lambda x,y,w,h:M[y:y+h,x:x+w].copy()
    y,x=np.mgrid[:16,:16];body=np.where((((y//8)+(x//8))%2)[...,None]>0,(167,91,79),(200,105,84)).astype(np.float32);trim=cut(24,160,8,16)
    def remake(T):
        out=dict(T)
        for i,R in pack.rules().items():
            n={d:True for d in pack.C3};n.update({d:v==1 for d,v in R[0].items() if v!=2});t=body.copy()
            if not n[1,0]:t[:,8:]=trim
            if not n[-1,0]:t[:,:8]=trim[:,::-1]
            if not n[0,-1]:t[0]=t[3]=(16,3,4);t[1]=(200,120,100);t[2]=(167,91,79)
            if not n[0,1]:t[15]=(16,3,4);t[14]=(200,120,100);t[13]=(78,34,29)
            out[i]=t
        for b,v in pack.BASE.items():
            for q in(0,1,2):out[v+q]=out[b]
        out[196]=out[197]=out[198]=body;out[121]=out[243];out[122]=out[244];out[123]=out[242];out[124]=out[243];return out
    r=ma.house2();a=Area(r.A[...,:3].copy(),set(r.solid),(),dy=0);a.al=(r.A[...,3]>127).astype(np.float32)
    paper=pack.common([cut(x*16,y*16,16,16) for y in range(5,8) for x in(5,6,7,8,9,10,11)]);w=np.tile(paper,(16,32,1));win=cut(48,64,32,32);ch=cut(104,32,32,32)
    for x,y in((48,96),(176,96),(304,96),(432,96)):w[y:y+32,x:x+32]=win
    for x in(112,240,368,496):
        q=ch[:,:min(32,512-x)];w[1:32,x:x+q.shape[1]]=q[1:];w[0,x:x+q.shape[1]]=q[1]
        if q.shape[1]<32:w[1:32,:32-q.shape[1]]=ch[1:,q.shape[1]:];w[0,:32-q.shape[1]]=ch[1,q.shape[1]:]
    b=cut(448,128,16,6);b=cut(464,129,16,6);wood=np.zeros((16,16,4),np.float32);wood[:6]=full(b)
    for n,sh,k in(('Mansion','Haunted Mansion',1.),('MansionNight','Haunted Mansion Night',.42)):
        pack.make(n,a,sh,[layer(n,full(w*k),.5)],(0,0,0) if k<1 else (252,216,171),env=0,platform=[wood]*3,order=45,sheet='TileCastle',remake=remake)
def station():
    """the grey station of Ventilation Venture: its machinery ground in front of the panelled wall with the portholes"""
    import vv
    L=[vv.main(),vv.tall()];M=np.clip(L[0].A,0,255).astype(np.float32)[...,:3];cut=lambda x,y,w,h:M[y:y+h,x:x+w].copy();brick=cut(32,224,16,16)
    for a in L:
        a.A=np.clip(a.A,0,255).astype(np.float32)[...,:3].copy()
        for x,y in a.solid:
            q=a.A[y*16:y*16+16,x*16:x*16+16]
            if q.size and q.max()<12:q[:]=brick
    w=np.tile(cut(96,48,16,16),(16,32,1))
    for x in range(0,512,64):w[64:144,x:x+64]=cut(64,80,64,80)
    p=[full(q) for q in(cut(176,176,16,16),)*3]
    def lift(T):T[246]=T[196]=T[197]=T[198]=brick;return T
    pack.make('SpaceStation',L,'Space Station',[layer('SpaceStation',full(w),.5)],(187,187,187),env=0,order=45,sheet='TileCastle',remake=lift)
def moss(t):
    g=(t[...,1]>t[...,0]+8);g=np.maximum.accumulate(g[::-1],0)[::-1];return g                      # the green and all above it
def castle():
    A=[]
    for r in(ec.roomA(),ec.roomB(),ec.roomC()):
        a=Area(r.A[...,:3].copy(),set(r.solid),(),dy=0);a.al=(r.A[...,3]>127).astype(np.float32);A.append(a)
    b=np.zeros((256,512,4),np.float32);b[16:]=ec.towers()
    pack.make('CastleRuins',A,'Castle Ruins',[layer('CastleRuins',b,.33)],ec.SKY['A'],env=0,order=45,sheet='TileCastle',remake=ruled(moss))
def show(n,theme):
    r=random.Random(4);S=rects((0,12,47,15),(8,8,14,9),(18,5,20,11),(24,9,30,9),(33,6,33,8),(36,4,42,7),(38,10,44,11),(12,3,12,3))
    a=Area(np.zeros((256,768,3),np.float32),S,(),dy=0,GameTheme='SMB3');a.mapobj(1003,2,10);f='C:/mvr_video/work/packs-%s.sfmb_map'%n;j0=a.json
    def j(s):
        q=j0(s);import base64,zlib;t=np.frombuffer(zlib.decompress(base64.b64decode(q['TileData'])),'<u2').reshape(a.v*16,-1).copy();t[t==25]=121
        for x in range(24,29):t[6,x]=165
        q['TileData']=base64.b64encode(zlib.compress(t.tobytes(),9)).decode();q['Theme']=theme;return q
    a.json=j;write(n,'test',[a],[(2*16,11*16)],out=f)
if __name__=='__main__':
    crypt();show('Crypt','Crypt');show('Graveyard','Graveyard');castle();show('CastleRuins','CastleRuins');mansion();show('Mansion','Mansion');show('MansionNight','MansionNight');station();show('SpaceStation','SpaceStation')
