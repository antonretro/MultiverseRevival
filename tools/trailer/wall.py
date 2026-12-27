"""The opening: one level, then more and more, all in motion, until hundreds fill the screen (used by trailer.py)."""
import json,os,numpy as np
from PIL import Image
O='C:/mvr_video/tr/wall/'
def order():
    """which level goes where: the good-looking, busy ones near the middle, neighbours of different styles"""
    f=O+'order.json'
    if os.path.exists(f):return json.load(open(f))
    L=json.load(open(O+'list.json',encoding='utf-8'));S=[]
    for k,l in enumerate(L):
        p=O+f'{k}.npy'
        if not os.path.exists(p):continue
        F=np.load(p,mmap_mode='r')[-1].astype(np.int16);g=np.abs(np.diff(F,axis=0)).sum(2)>30;M=np.abs(np.load(p,mmap_mode='r')[7].astype(np.int16)-F).sum(2)>30
        q=(F//24);col=len(np.unique(q.reshape(-1,3),axis=0));tiles=[g[y:y+26,x:x+26].mean()>.03 for y in range(0,208,26) for x in range(0,416,26)]
        mv=int(open(O+f'{k}.txt').read());H=(np.abs(F[:,16:]-F[:,:-16]).sum(2)<20).mean()                 # H: how much of the picture is the same tile again and again
        S.append((min(float(np.mean(tiles)),.7)*1.5+min(col,120)/120+(1.2 if mv>=20 else -1.5)-(F.mean()<14)*2-(float(np.mean(tiles))<.22)*1.5-max(0,H-.6)*0,k,l['style'],l['theme']))
    S.sort(reverse=True);S=[s for s in S if s[0]>.45];out=[];rest=S[:]
    while rest:                                                       # best first, but not the style and theme of the last few
        rec=[(s[2],s[3]) for s in out[-7:]];st=[s[2] for s in out[-2:]]
        i=next((i for i,s in enumerate(rest[:140]) if (s[2],s[3]) not in rec and s[2] not in st),None)
        if i is None:i=next((i for i,s in enumerate(rest[:140]) if (s[2],s[3]) not in rec),0)
        out.append(rest.pop(i))
    json.dump([s[1] for s in out],open(f,'w'));return [s[1] for s in out]
MIPS=(416,208,104,52)
HERO=['m3d','water','edge','mush','desert','sea','autk','tower','indigo']           # the middle one and its eight neighbours: whole runs at 60 pictures a second
def hero(tag,w,h,n=540):
    import subprocess
    f='C:/mvr_video/tr/v_'+tag+'.mkv';b=subprocess.run(['ffmpeg','-v','error','-i',f,'-frames:v',str(n),'-vf','crop=1248:702:0:9,scale=%d:%d:flags=%s'%(w,h,'neighbor' if w==416 else 'area'),'-f','rawvideo','-pix_fmt','rgb24','-'],capture_output=True).stdout
    return np.frombuffer(b,np.uint8).reshape(-1,h,w,3)
class Wall:
    def __init__(s,first=None,n=None):
        I=order()
        L=json.load(open(O+'list.json',encoding='utf-8'));import sys;sys.path.insert(0,'C:/mvr_video/tr');from mix import T,f as fl
        own=[next(k for k,l in enumerate(L) if l['file']==fl(T[t])) for t in HERO];I=own+[i for i in I if i not in own]
        C=sorted(((x,y) for x in range(-16,17) for y in range(-16,17)),key=lambda c:(max(abs(c[0]),abs(c[1])),(c[0]*7+c[1]*13)%11));R=max(r for r in range(17) if (2*r+1)**2<=len(I));s.R=R
        s.at={c:i for c,i in zip(C,I) if max(abs(c[0]),abs(c[1]))<=R};s.n=len(s.at);s.mip={};s.vid=first is not None
        for c,i in s.at.items():
            r=max(abs(c[0]),abs(c[1]))
            if r<2 and not os.path.exists(O+f'{i}.npy'):continue
            F=np.load(O+f'{i}.npy');F=F[:15]
            for w in MIPS:
                if w==416 and r>2 or w==208 and r>5:continue
                h=w*234//416;s.mip[c,w]=F if w==416 else np.stack([np.asarray(Image.fromarray(f).resize((w,h),Image.BOX)) for f in F])
        s.hero={}
        for q,(c,t) in enumerate(zip(C,HERO)):s.hero[c]=(hero(t,416,234),) if q==0 else (hero(t,208,117),)
        print('wall',s.n,'levels, rings',R,flush=True)
    def frame(s,t,cw,W=1920,H=1080,mid=None):
        """t = game tick, cw = how wide one level is on screen (px, any fraction); mid = the middle level's own picture (1080p)"""
        ch=cw*9/16;rx=int(np.ceil((W/2/cw)-.5));ry=int(np.ceil((H/2/ch)-.5));rx=min(rx,s.R);ry=min(ry,s.R)
        w=next((m for m in reversed(MIPS) if m>=cw*.98),416);r=max(rx,ry)
        if r>2:w=min(w,208)
        if r>5:w=min(w,104)
        h=w*234//416;A=np.zeros(((2*ry+1)*h,(2*rx+1)*w,3),np.uint8);j=int(t/4)
        for y in range(-ry,ry+1):
            for x in range(-rx,rx+1):
                Y=s.hero.get((x,y))
                if Y is not None and w>52:
                    G=Y[0];n=len(G);q=int(t)%(2*n-2);G=G[q if q<n else 2*n-2-q];G=G if G.shape[1]==w else np.asarray(Image.fromarray(G).resize((w,h),Image.NEAREST if G.shape[1]<w else Image.BOX));A[(y+ry)*h:(y+ry+1)*h,(x+rx)*w:(x+rx+1)*w]=G;continue
                F=s.mip.get(((x,y),w))
                if F is None:continue
                k=(j+(x*5+y*3)%7)%28;k=k if k<15 else 28-k                                # there and back: no jump in a loop
                A[(y+ry)*h:(y+ry+1)*h,(x+rx)*w:(x+rx+1)*w]=F[min(k,len(F)-1)]
        # lines between the levels
        g=max(1,round(w*.012))
        for x in range(2*rx+1):A[:,x*w:x*w+g]=0;A[:,(x+1)*w-g:(x+1)*w]=0
        for y in range(2*ry+1):A[y*h:y*h+g]=0;A[(y+1)*h-g:(y+1)*h]=0
        z=cw/w;zy=ch/h;bw,bh=W/z,H/zy;cx,cy=A.shape[1]/2,A.shape[0]/2;box=[cx-bw/2,cy-bh/2,cx+bw/2,cy+bh/2]
        px,py=max(0,-box[0]),max(0,-box[1])
        if px>0 or py>0:
            px,py=int(np.ceil(px))+1,int(np.ceil(py))+1;A=np.pad(A,((py,py),(px,px),(0,0)));box=[box[0]+px,box[1]+py,box[2]+px,box[3]+py]
        if z>1.5:                                                                # big pixels stay crisp
            q=int(np.ceil(z));x0,y0,x1,y1=int(box[0]),int(box[1]),int(np.ceil(box[2])),int(np.ceil(box[3]));A=np.repeat(np.repeat(A[y0:y1,x0:x1],q,0),q,1);box=[(box[0]-x0)*q,(box[1]-y0)*q,(box[2]-x0)*q,(box[3]-y0)*q]
        return np.asarray(Image.fromarray(A).resize((W,H),Image.BILINEAR,box=tuple(box))).copy()
def width(u,R):
    """u 0..1 -> width of one level: a slow start, then the same factor every moment"""
    a,b=1920.,1920./(2*R+.6);e=u*u*(3-2*u)*.55+u*.45;return a*(b/a)**e
FIRST=None
