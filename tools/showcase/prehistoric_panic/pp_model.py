"""tile pictures of Prehistoric Panic and the tile number of every cell"""
import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np,pickle
from PIL import Image,ImageDraw
import pp_layout as L,autotile as AT
from pp_read import W,C,OX
from pp_wall import TEX
cl,miss,base=pickle.load(open('C:/mvr_video/work/pp/clu.pkl','rb'))
_at={c:np.median(np.stack(q['a']),0) for q in cl for c in q['c']}
P=lambda x,y:_at[x,y]
G={242:P(6,19),244:P(11,19),248:P(30,3),250:P(35,3),251:P(6,20),252:P(11,23),254:P(35,1),246:P(1,21)}      # grass and plain rock
VARS={243:[P(3,20),P(4,20)],245:[P(18,20),P(18,21)],247:[P(11,20),P(11,22)],249:[P(31,3),P(32,3)],246:[P(1,21),P(1,24),P(8,21)]}
G[253]=P(35,1)[:,::-1]                                                                                # never shown: the mirrored one
R={8:P(69,12),9:P(1,20),10:P(74,12),24:P(24,15),25:P(1,21),26:P(35,14),40:P(45,15),41:P(46,15),42:P(50,15)}  # bare rock
CAP={'t>':P(2,20),'t<':P(12,23),'l^':P(24,16),'lv':P(24,14),'r^':P(35,15),'rv':P(35,13)}                    # where grass begins or ends
_x=np.arange(16)[None,:]*np.ones((16,1));_y=_x.T;LH,RH,TH,BH=_x<8,_x>7,_y<8,_y>7;ALL=_x>=0
def layer(ts):
    """lay the grass of several edge tiles over plain rock; each may be limited to its half"""
    o=G[246].copy();best=np.zeros((16,16))
    for t,k in ts:
        green=(t[...,1]>t[...,0]+25);dark=np.clip((G[246]-t).sum(2),0,None);s=np.where(green,1000,np.where(dark>18,dark,0))*k;m=s>best;o[m]=t[m];best[m]=s[m]
    return o
def compose(n):                                     # n: 3x3 neighbours
    u,d,l,r=n[0][1],n[2][1],n[1][0],n[1][2];t=[];col=not l and not r;row=not u and not d
    kl,kr=(LH,RH) if col else (ALL,ALL);kt,kb=(TH,BH) if row else (ALL,ALL)
    if not u:
        if l and r:t.append((VARS[243][0],kt))
        if not l:t.append((G[242],kl&kt))
        if not r:t.append((G[244],kr&kt))
    if not d:
        if l and r:t.append((VARS[249][0],kb))
        if not l:t.append((G[248],kl&kb))
        if not r:t.append((G[250],kr&kb))
    if u and d:
        if not l:t.append((VARS[245][0],kl))
        if not r:t.append((VARS[247][0],kr))
    for a,b,k in((0,0,251),(0,2,252),(2,0,253),(2,2,254)):
        if n[a][1] and n[1][b] and not n[a][b]:t.append((G[k],ALL))
    return layer(t)
def alpha(n):
    """the three rounded-off pixels rows outside an open corner are see-through"""
    u,d,l,r=n[0][1],n[2][1],n[1][0],n[1][2];m=np.ones((16,16),bool)
    if not u and not l:m&=_x+_y>=3
    if not u and not r:m&=(15-_x)+_y>=3
    if not d and not l:m&=_x+(15-_y)>=3
    if not d and not r:m&=(15-_x)+(15-_y)>=3
    return m
OPEN={}
def shapes():
    """tile number -> picture, for all 71 ground numbers"""
    import itertools;S={}
    for bits in itertools.product((0,1),repeat=8):
        n=[[bits[0],bits[1],bits[2]],[bits[3],1,bits[4]],[bits[5],bits[6],bits[7]]]
        Wd=7;T=[0]*(Wd*5)
        for r in range(3):
            for c in range(3):
                if n[r][c]:T[(r+1)*Wd+c+2]=121
        S.setdefault(AT.shape(T,Wd,5,54)[2*Wd+3],[]).append(n)
    O={}
    for i,l in S.items():
        for b,v in AT.BASE.items():
            if v<=i<v+3:i=b
        if i in O:continue
        OPEN.setdefault(i,l[0]);s=[compose(n) for n in l];O[i]=s[int(np.argmin([sum(np.abs(a-b).mean() for b in s) for a in s]))]
    O.update({k:v for k,v in G.items()})
    for b,v in AT.BASE.items():
        for k in range(3):O[v+k]=VARS[b][[0,1,min(2,len(VARS[b])-1)][k]] if b in VARS else O.get(b,G[246])
    for b in VARS:O[b]=VARS[b][0]
    return O
def cells():
    """what every ground cell shows: a tile number, plus a cap picture where grass ends"""
    kinds={}
    for b,v in VARS.items():
        if b!=246:kinds.update({('g',b,k):t for k,t in enumerate(v)})
    kinds.update({('g',b,0):t for b,t in G.items() if b not in(243,245,247,249,246)});kinds.update({('b',k,0):t for k,t in R.items() if k!=25});kinds.update({('f',246,k):t for k,t in enumerate(VARS[246])});kinds.update({('c',k,0):t for k,t in CAP.items()})
    side={242:('g242','b8'),}
    ok={242:[('g',242,0),('b',8,0)],243:[('g',243,0),('g',243,1),('b',9,0),('c','t>',0),('c','t<',0)],244:[('g',244,0),('b',10,0)],245:[('g',245,0),('g',245,1),('b',24,0),('c','l^',0),('c','lv',0)],247:[('g',247,0),('g',247,1),('b',26,0),('c','r^',0),('c','rv',0)],
        248:[('g',248,0),('b',40,0)],249:[('g',249,0),('g',249,1),('b',41,0)],250:[('g',250,0),('b',42,0)],246:[('f',246,0),('f',246,1),('f',246,2)]}
    D={}
    for (x,y) in sorted(L.g):
        b=base[x,y];o=ok.get(b)
        if not o:D[x,y]=(('g',b,0),0);continue
        a=W[y*16:y*16+16,OX+x*16:OX+x*16+16].astype(float);c=C[y*16:y*16+16,OX+x*16:OX+x*16+16]
        if a.shape!=(16,16,3) or (c>2).mean()<.4:D[x,y]=(None,99);continue
        e=[float(np.median(np.abs(kinds[k]-a).sum(2)[c>2]))+float(np.abs(kinds[k]-a).sum(2)[c>2].mean()) for k in o];i=int(np.argmin(e));D[x,y]=(o[i],e[i])
    return D,kinds
if __name__=='__main__':
    D,K=cells();print('unsure',[(c,k[:2] if k else k,round(e)) for c,(k,e) in D.items() if e>45])
    from collections import Counter
    print(Counter(k for k,_ in D.values()))
    O=shapes();print(len(O),'ground numbers',[i for i in range(184,255) if i not in O])
    o=Image.new('RGB',(16*70,5*84));d=ImageDraw.Draw(o)
    for n,i in enumerate(range(184,255)):
        if i in O:o.paste(Image.fromarray(O[i].astype(np.uint8)).resize((64,64),0),(n%16*70,n//16*84));d.text((n%16*70,n//16*84+64),str(i),fill='white')
    o.save('C:/mvr_video/work/m.png')
