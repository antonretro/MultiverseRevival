"""The 2.0 trailer. python trailer.py seg <n>[,n..] | join | list. Cuts sit on the beat of Sunset (128.5 bpm)."""
import sys,os,re,subprocess,numpy as np,cvlite as cv2,wave
sys.path.insert(0,'C:/mvr_video/tr');import wall
from PIL import Image,ImageDraw,ImageFont,ImageFilter
O='C:/mvr_video/tr/';BAR=240/128.5;W,H=1920,1080;K=9
def fr(t):return round(t*BAR*60)
FT='C:/mvr_2/data/ours/Resources/Font/ui-black.ttf'
def font(s):return ImageFont.truetype(FT,s)
def ease(t):t=min(1,max(0,t));return 1-(1-t)**3
def back(t):t=min(1,max(0,t));c=1.9;return 1+(c+1)*(t-1)**3+c*(t-1)**2
def label(txt,size,fill=(255,255,255),edge=(10,12,30),w=None,shadow=8):
    w=w if w is not None else max(4,size//11);f=font(size);b=ImageDraw.Draw(Image.new('L',(1,1))).multiline_textbbox((0,0),txt,font=f,stroke_width=w,align='center',spacing=size//6)
    p=30;im=Image.new('RGBA',(b[2]-b[0]+2*p,b[3]-b[1]+2*p+shadow));d=ImageDraw.Draw(im);q=dict(font=f,align='center',spacing=size//6)
    d.multiline_text((p-b[0],p-b[1]+shadow),txt,fill=(0,0,0,150),stroke_width=w,stroke_fill=(0,0,0,150),**q);d.multiline_text((p-b[0],p-b[1]),txt,fill=fill,stroke_width=w,stroke_fill=edge,**q);return np.asarray(im)
def put(F,A,cx,cy,s=1.,a=1.):
    if a<=0 or s<=.02:return
    # placed and scaled to fractions of a pixel: whole pixels only made a slow zoom tremble
    h,w=A.shape[:2];x0,y0=max(0,int(np.ceil(cx-w*s/2))),max(0,int(np.ceil(cy-h*s/2)));x1,y1=min(W,int(np.floor(cx+w*s/2))),min(H,int(np.floor(cy+h*s/2)))
    if x1<=x0 or y1<=y0:return
    f=lambda v,c,n:min(n,max(0.,(v-c)/s+n/2));P=np.asarray(Image.fromarray(A).resize((x1-x0,y1-y0),Image.BICUBIC,box=(f(x0,cx,w),f(y0,cy,h),f(x1,cx,w),f(y1,cy,h))))
    al=P[...,3:].astype(np.float32)/255*a;R=F[y0:y1,x0:x1];R[:]=(R*(1-al)+P[...,:3]*al+.5).astype(np.uint8)
def pop(F,A,cx,cy,t,n,s=1.,out=8):
    """comes in with a bounce, leaves by fading; t frame now, n frames it stays"""
    if 0<=t<n:put(F,A,cx,cy,s*(.6+.4*back(t/11)),min(1,t/4)*min(1,(n-t)/out) if out else min(1,t/4))
def vid(f,ss,n):
    p=subprocess.Popen(['ffmpeg','-v','error','-ss',f'{ss:.4f}','-i',O+f,'-frames:v',str(n),'-r','60','-f','rawvideo','-pix_fmt','rgb24','-'],stdout=subprocess.PIPE)
    w,h=map(int,subprocess.run(['ffprobe','-v','error','-select_streams','v','-show_entries','stream=width,height','-of','csv=p=0',O+f],capture_output=True,text=True).stdout.strip().split(',')[:2]);L=None
    for i in range(n):
        b=p.stdout.read(w*h*3)
        if len(b)==w*h*3:L=np.frombuffer(b,np.uint8).reshape(h,w,3)
        yield L.copy()
    p.stdout.close();p.wait()
def full(I):
    if I.shape[0]==1080:return I
    I=I[9:711];return cv2.resize(cv2.resize(I,(2080,1170),interpolation=cv2.INTER_NEAREST),(W,H),interpolation=cv2.INTER_AREA)
def soft(I):return cv2.resize(I[9:711],(W,H),interpolation=Image.LANCZOS)
def close(I,x,y):x=int(np.clip(x,0,1248-960));y=int(np.clip(y,0,720-540));return np.repeat(np.repeat(I[y:y+540,x:x+960],2,0),2,1).copy()
def pos(tag):
    P=[]
    for l in open(O+tag+'.pos'):
        if 'px=' not in l:continue
        a=re.search(r'px=([\d.-]+) py=([\d.-]+) cam=([\d.-]+),([\d.-]+)',l);P.append(((float(a[1])-float(a[3]))*3,(float(a[2])-float(a[4]))*3))
    P=np.array(P);k=np.ones(41)/41;return np.stack([np.convolve(np.pad(P[:,i],20,'edge'),k,'valid') for i in(0,1)],1)
def clip(tag,off,n,near=True,look=90,dy=-40):
    Q=pos(tag) if near else None
    for i,I in enumerate(vid(tag+'.mkv',off/60,n)):
        if near:q=Q[min(off+i,len(Q)-1)];yield close(I,q[0]+look-480,q[1]+dy-270)
        else:yield full(I)
def zoom(F,s):
    if s<=1.0005:return F
    w,h=W/s,H/s;return np.asarray(Image.fromarray(F).resize((W,H),Image.BILINEAR,box=((W-w)/2,(H-h)/2,(W+w)/2,(H+h)/2))).copy()
VG=None
def shade(F,k):return (F*k).astype(np.uint8)
def bottom(F,k=.55):
    r=np.linspace(1,k,300,dtype=np.float32)[:,None,None];F[-300:]=(F[-300:]*r).astype(np.uint8);return F
def shot(it,cap=None,tag=None,size=112,hit=True,capat=0,cy=150,n=None,push=.03):
    C=label(cap,size) if cap else None;T=label(tag,50,(255,214,64)) if tag else None
    for i,F in enumerate(it):
        F=zoom(F,1+(.07*(1-ease(i/12)) if hit else 0)+push*i/n)
        if T is not None:F=bottom(F)
        if hit and i<5:F=cv2.addWeighted(F,1-.5*(1-i/5),np.full_like(F,255),.5*(1-i/5),0)
        if C is not None:pop(F,C,W/2,cy,i-capat,n-capat)
        if T is not None:pop(F,T,60+T.shape[1]/2,H-85,i,n,out=5)
        yield F
S=[('SMB','Super Mario Bros.'),('SMB2','Super Mario Bros. 2'),('SMB3','Super Mario Bros. 3'),('SMW','Super Mario World'),('YoshiIsland',"Yoshi's Island"),('SML1GB','Super Mario Land'),('WL2','Wario Land 2'),('NSMBU','New Super Mario Bros. U'),('Stickman','Stickman'),('SM64','Super Mario 64')]
def sty(s):return np.load(O+'t64.npy',mmap_mode='r') if s=='SM64' else np.load(O+f'sj_{s}.npy',mmap_mode='r')
def logo(w):
    L=Image.open('C:/mvr_2/data/ours/TitleLogoRevival.png').convert('RGBA');L=L.crop(L.getbbox());h=round(L.height*w/L.width);p=40;B=Image.new('RGBA',(w+2*p,h+2*p));L=L.resize((w,h),Image.LANCZOS)
    s=Image.new('RGBA',B.size);s.paste((0,0,0,190),(p,p+14),L.getchannel('A'));B=Image.alpha_composite(s.filter(ImageFilter.GaussianBlur(12)),B);B.alpha_composite(L,(p,p));return np.asarray(B)
# ---- the scenes
def wallwalk(u,R):return wall.width(u,R)
WALL=None
def getwall():
    global WALL
    if WALL is None:WALL=wall.Wall(first=wall.FIRST)
    return WALL
def intro(n):
    """one level, then its neighbours, then hundreds: the picture never stops going back until the beat drops"""
    a=label('Mario Multiverse',150);b=label('is finally out of beta.',140,(255,214,64));w=getwall();m=fr(1.35);e=fr(2.8)
    for i in range(n):
        u=max(0,(i-fr(.3))/(n-fr(.3)));F=w.frame(i,wall.width(u,w.R))
        if i<24:F=shade(F,ease(i/24))
        k=ease((i-14)/20)*(1-ease((i-e)/12));F=shade(F,1-.27*k)
        if i>=14 and i<m:put(F,a,W/2,H/2,.96+.06*i/m,min(1,(i-14)/14)*min(1,(m-i)/8))
        elif m<=i<e:put(F,b,W/2,H/2,.96+.06*(i-m)/(e-m),min(1,(i-m)/8)*min(1,(e-i)/8))
        yield F
def grid(n,after=None):
    """the logo lands on all of it"""
    w=getwall();L=logo(1240);z=wall.width(1,w.R)
    for i in range(n):
        F=w.frame(fr(3)+i,z*(1.10-.10*ease(i/30))*(1+.05*i/n));F=shade(F,1-.36*ease(i/14))
        put(F,L,W/2,H/2+6*np.sin(i/25),1.0+1.6*(1-ease(i/11)),min(1,(i+1)/4))
        if i<8:F=cv2.addWeighted(F,i/8,np.full_like(F,255),1-i/8,0)
        yield F
def dive(n):
    """back to the wall for a moment, then straight into one of its levels"""
    w=getwall();a=label('Old levels. New levels.',140);b=label('All in one game.',140,(255,214,64));m=n//2;z=wall.width(1,w.R)
    for i in range(n):
        u=ease(max(0,(i-n*.72)/(n*.28)))**2 if i>n*.72 else 0;F=w.frame(fr(21)+i,z*(1+.12*i/n)*(1920/z)**u);F=shade(F,.66+.34*u)
        if i<6:F=cv2.addWeighted(F,.4+.1*i,np.full_like(F,255),.6-.1*i,0)
        e=int(n*.8);pop(F,a,W/2,H/2-95,i,e,out=8);pop(F,b,W/2,H/2+95,i-m+18,e-m+18,out=8);yield F
def styles(n):
    st=[(0,'SMB',S[0][1],4)]+[(4+2*k,s,t,4 if s=='SM64' else 2) for k,(s,t) in enumerate(S[1:])];one=label('One level.',108);anyy=label('Any style.',108);t0=0;be=BAR/4
    for b,s,t,l in st:
        a,z=round(b*be*60),round((b+l)*be*60);D=sty(s);T=label(t,50,(255,214,64));off=0
        for i in range(a,z):
            j=i-a;q=min(len(D)-1,round(j*60/(z-a)) if s=='SMB' else j);F=soft(np.asarray(D[q])) if s=='SM64' else close(np.asarray(D[q]),190,170);F=zoom(F,1+.06*(1-ease(j/10)));F=bottom(F)
            if j<4:F=cv2.addWeighted(F,.6+.1*j,np.full_like(F,255),.4-.1*j,0)
            pop(F,T,60+T.shape[1]/2,85,j,z-a,out=0)
            if b==0:pop(F,one,W/2,H-86,j,z-a)
            else:pop(F,anyy,W/2,H-86,i-round(4*be*60),n-round(4*be*60))
            yield F
def editor(n):
    L=[np.asarray(Image.open(O+f'w_edq{k}/p.txt.s.bmp').convert('RGB')) for k in range(17)];C=label('Build your own levels.',112);m=n-fr(.4)
    for i in range(n):
        F=L[min(16,int(i/m*17))].copy();F=zoom(F,1.0+.05*i/n+(.07*(1-ease(i/12))));F=bottom(F)
        if i<5:F=cv2.addWeighted(F,.5+.1*i,np.full_like(F,255),.5-.1*i,0)
        pop(F,C,W/2,H-135,i,n);yield F
def lost(n):
    a=label('Lost levels.',170);b=label('Rebuilt.',170,(255,214,64));m=n//2
    for i,F in enumerate(vid('cin.mp4.video.mp4',5.0,n)):
        F=shade(zoom(F,1.1-.05*i/n),.45)
        if i<7:F=cv2.addWeighted(F,i/7,np.full_like(F,255),1-i/7,0)
        pop(F,a,W/2,H/2-110,i,n,out=5);pop(F,b,W/2,H/2+110,i-m,n-m,out=5);yield F
def bg(i,n):
    y=np.linspace(0,1,H,dtype=np.float32)[:,None];G=np.stack([18+20*y,26+16*y,74-34*y],-1);return np.repeat(G,W,1).astype(np.uint8)
def dots(F,i):
    s=192;o=int(i*.7)%s;T=Image.new('L',(s*4,s*4));d=ImageDraw.Draw(T)
    for x,y in((0,0),(1,1)):
        for a in(0,1):
            for b in(0,1):d.ellipse(((x+2*a)*s*2+s-46,(y+2*b)*s*2+s-46,(x+2*a)*s*2+s+46,(y+2*b)*s*2+s+46),fill=255) if a+b==0 else None
    M=np.asarray(T.resize((s,s),Image.LANCZOS),np.float32)/255;M=np.tile(M,(H//s+3,W//s+3))[s-o:s-o+H,s-o:s-o+W,None];return (F*(1-M)+np.array([40,52,120],np.float32)*M).astype(np.uint8)
def places(n):
    N=['Windows','Mac','Linux','Android','Nintendo 3DS','Wii','Wii U','Your browser'];T=label('Play it anywhere.',120);col=[(230,60,60),(255,170,40),(60,170,80),(50,120,220)];C=[]
    for k,s in enumerate(N):
        im=Image.new('RGBA',(430,190));d=ImageDraw.Draw(im);d.rounded_rectangle((8,16,421,181),40,fill=(0,0,0,120));d.rounded_rectangle((8,6,421,171),40,fill=col[(k+k//4)%4]+(255,),outline=(255,255,255,255),width=7);d.text((215,88),s,font=font(50),fill='white',anchor='mm',stroke_width=3,stroke_fill=(20,20,40));C.append(np.asarray(im))
    for i in range(n):
        F=dots(bg(i,n),i);pop(F,T,W/2,215,i,10**6)
        for k,c in enumerate(C):pop(F,c,W/2+(k%4-1.5)*452,500+(k//4)*230,i-round(k*BAR/4*60*.92),10**6)
        if i<5:F=cv2.addWeighted(F,.5+.1*i,np.full_like(F,255),.5-.1*i,0)
        yield F
def end(n):
    L=logo(1000);a=label('2.0  The Restored Update',92,(255,214,64));b=label('Out now!',150);c=label('Download at antonretro.com',84);be=BAR/4*60
    for i in range(n):
        F=dots(bg(i,n),i);put(F,L,W/2,300+5*np.sin(i/25),.5+.5*back(i/16),min(1,i/3));pop(F,a,W/2,600,i-round(2*be),10**6);pop(F,b,W/2,755,i-round(4*be),10**6);pop(F,c,W/2,925,i-round(6*be),10**6)
        if i<8:F=cv2.addWeighted(F,i/8,np.full_like(F,255),1-i/8,0)
        yield shade(F,min(1,(n-i)/40)) if n-i<40 else F
def wonder(n):
    g=50
    for i in range(g):yield np.zeros((H,W,3),np.uint8)
    m=n-g
    for i,F in enumerate(vid('walk3.mkv',0,m)):
        k=ease(i/45)*min(1,(m-i)/50);z=1.16;h0,w0=F.shape[:2];w=min(w0/z,h0/z*W/H);h=w*H/W;x,y=(w0-w)*.30,h0-h-2;F=np.asarray(Image.fromarray(F).resize((W,H),Image.BICUBIC,box=(x,y,x+w,y+h))).copy()
        if i<60 or m-i<50:F=shade(F,k)
        F[:86]=0;F[-86:]=0;yield F
def one(f,ss,**k):return lambda n:shot(vid(f,ss,n),n=n,**k)
def cl(src,off,near=True,look=90,dy=-40,**k):return lambda n:shot(clip(src,off,n,near,look,dy),n=n,**k)
def lv(src,off,look=70,dy=-20,title=None,by=None,**k):
    def go(n):
        A=label(title,54,(255,214,64)) if title else None;B=label(by,40,(255,255,255)) if by else None
        for i,F in enumerate(shot(clip('v_'+src,off,n,True,look,dy),n=n,push=.02,**k)):
            if A is not None:F=bottom(F);j=ease((i+3)/9);put(F,A,60+A.shape[1]/2-70*(1-j),H-128,1,j);put(F,B,60+B.shape[1]/2-70*(1-j),H-62,1,j)
            yield F
    return go
def rebuilt(n):
    a=label('Even lost levels, rebuilt.',120)
    for i,F in enumerate(shot(clip('prB',112,n,True,90,-40),n=n,tag='Prehistoric Panic  by TheLBcats')):pop(F,a,W/2,150,i,n);yield F
P=[(0,3,intro),(3,5,grid),(5,11,styles),
 (11,12.5,cl('c_mega',0,look=230,dy=-90,cap='Go big.')),(12.5,13.5,cl('c_banz',10,near=False,cap='Look out!')),(13.5,14.5,cl('c_bow',10,look=370,cap='Fight the bosses.')),(14.5,15.5,one('air.mp4.video.mp4',5.4)),
 (15.5,16.5,cl('c_wind',20,cap='Brave the wind.',cy=H-95)),(16.5,18,one('aut.mp4.video.mp4',4.2)),
 (18,20,editor),(20,21,lv('pebble',395,cap='Then play them.')),
 (21,22.5,dive),
 (22.5,23,lv('m3d',240,title='3D World Shenanigans!',by='by Super Hamoody World  2019')),
 (23,23.5,lv('indigo',96,title='Indigo Caves',by='by GateteVerde  2020')),
 (23.5,24,lv('water',372,title='Watery Falls',by='by JDFRG  2020')),
 (24,24.5,lv('edge',215,title="The Airship's Edge 2",by='by JeromeBotang  2020')),
 (24.5,25,lv('volc',20,title='Welcome back to 1-1!',by='by MisterBeanJeans')),
 (25,25.5,lv('mush',232,title='Mushroom Heights',by='by Hamster Man')),
 (25.5,26,lv('autk',150,title='autumn in the mushroom kingdom',by='by EmaxCapoYT  2021')),
 (26,26.5,lv('tower',330,title='Tower Of Perrril',by='by Xorel')),
 (26.5,27,lv('desert',60,title='Desert Expedition',by='by LFMoth  2026')),
 (27,27.5,lv('sunset',386,title='Sunset Duty',by='by pixelbud15  2026')),
 (27.5,28.25,rebuilt),(28.25,29,cl('hoB',480,tag='Honeycomb Hustle & Buzzle  by TheLBcats')),
 (29,31.25,places),(31.25,35,end),(35,35+10.6/BAR,wonder)]
def seg(k):
    a,b,f=P[k];n=fr(b)-fr(a);o=O+f'seg/{k:02d}.mkv';p=subprocess.Popen(['ffmpeg','-v','error','-y','-f','rawvideo','-pix_fmt','rgb24','-s','1920x1080','-r','60','-i','-','-c:v','libx264','-preset','veryfast','-crf','13','-pix_fmt','yuv420p','-color_primaries','bt709','-color_trc','bt709','-colorspace','bt709','-vf','scale=out_color_matrix=bt709',o+'.tmp.mkv'],stdin=subprocess.PIPE);c=0
    for F in f(n):
        if c<n:p.stdin.write(np.ascontiguousarray(F).tobytes());c+=1
    p.stdin.close();p.wait();os.replace(o+'.tmp.mkv',o);print(k,n,c,flush=True)
if __name__=='__main__':
    if sys.argv[1]=='list':print([(i,p[0],fr(p[1])-fr(p[0])) for i,p in enumerate(P)],fr(P[-1][1])/60)
    if sys.argv[1]=='seg':
        for k in sys.argv[2].split(','):seg(int(k))
