"""vv2.py [VERT] : Ventilation Venture's light rooms (L) and vents (V) on one common map: he always steps out of a door exactly where he stepped in, so the camera carries over"""
import sys,numpy as np,warnings
from PIL import Image
warnings.simplefilter('ignore');V='C:/mvr_video/yt/vv/';VERT=sys.argv[1]=='T';T0=36;H,W=(1500,1000) if VERT else (300,2600);OX,OY=(300,700) if VERT else (200,30)
SEG=('V c:15:95|L c:104:115|V c:118:242|L c:245:270|L d:0:13|L d:25:55|L d:59:67|V d:71:118|L d:122:138|V d:142:191|L d:195:203' if VERT else 'L a:222:228|V a:233:256|L a:262:275|L b:0:9|V b:15:31|L b:38:47|V b:51:59|V b:63:138|L b:142:151|V b:156:188|L b:192:211' if sys.argv[1]=='H2' else 'L a:5:38|V a:42:59|L a:63:82|V a:88:113|L a:118:134|V a:139:172|L a:177:216').split('|')
from scipy.ndimage import uniform_filter
S=np.zeros((H,W),np.float32);N=np.zeros((H,W),bool);R={k:[] for k in 'LV'};Q={k:[] for k in 'LV'};x=y=0
def feat(f):
    g=np.log(f.astype(np.float32).sum(2)/3+10);return np.clip((g-uniform_filter(g,17))/.3,-1,1)
def cost(q,x,y,st=3):
    a,b=OY+y,OX+x
    if a<0 or b<0 or a+240>H or b+416>W:return 99
    n=N[a+T0:a+236:st,b+4:b+412:st];m=n.mean()
    return np.abs(S[a+T0:a+236:st,b+4:b+412:st]-q[T0:236:st,4:412:st])[n].mean()+.12*(1-m) if m>.3 else 99
def look(q,X,Y,st):
    C=sorted((cost(q,xx,yy,st)+.0002*(abs(xx-x)+abs(yy-y)),xx,yy) for yy in Y for xx in X);b=C[0]
    for r in(2,1):
        c,bx,by=b
        for dy in((-r,0,r) if VERT else (0,)):
            for dx in(-r,0,r):
                c=cost(q,bx+dx,by+dy)
                if c<b[0]:b=(c,bx+dx,by+dy)
    return b
for g in SEG:
    k,r=g.split();n,i0,i1=r.split(':');F=np.load(V+n+'.npy',mmap_mode='r');bad=0;at=None;cs=[];new=True
    for i in range(int(i0),int(i1)):
        f=np.asarray(F[i]);q=feat(f)
        if not N.any():b=(0,0,0)
        else:
            b=look(q,(x-2,x,x+2) if VERT else range(x-40,x+41,2),range(y-48,y+49,2) if VERT else (0,),4)
            if b[0]>.42 or new:
                ys,xs=np.nonzero(N);c=look(q,(x,) if VERT else range(xs.min()-OX-4,xs.max()-OX-150,3),range(ys.min()-OY-150,ys.max()-OY-130,3) if VERT else (0,),5);b=min(b,c)
        if b[0]>.42:bad+=1;continue
        x,y=b[1:];new=False;at=at or(i,x,y);cs.append(b[0]);s=slice(OY+y+T0,OY+y+240),slice(OX+x+3,OX+x+415);S[s]=np.where(N[s],S[s]*.8+q[T0:,3:415]*.2,q[T0:,3:415]);N[s]=True;R[k].append((f,x,y));Q[k].append((n,i,x,y))
    print(g,'from',at,'to',(x,y),'lost',bad,'cost',np.round(np.percentile(cs,(50,95)),2) if cs else '')
np.savez(V+sys.argv[1]+'_pos.npz',**{k:np.array([(ord(n0),i0,a,b) for n0,i0,a,b in Q[k]]) for k in 'LV'});A=[(a,b) for k in 'LV' for _,a,b in R[k]];x0=min(a for a,_ in A);y0=min(b for _,b in A);w=416+max(a for a,_ in A)-x0;h=240+max(b for _,b in A)-y0
for k in 'LV':
    M=np.zeros((h,w,3),np.uint8);Fr=R[k][::max(1,len(R[k])//260)]
    for c in range(0,w,64):
        L=[]
        for f,a,b in Fr:
            a-=x0;b-=y0;l,r=max(c,a+3),min(c+64,a+415,w)
            if r<=l:continue
            z=np.full((h,64,3),np.nan,np.float32);z[b+T0:b+240,l-c:r-c]=f[T0:,l-a:r-a];L.append(z)
        if L:q=np.nan_to_num(np.nanmedian(np.stack(L[::max(1,len(L)//30)]),0));M[:,c:c+64]=q[:,:w-c]
    Image.fromarray(M).save(V+sys.argv[1]+k+'.png');print(k,M.shape)
