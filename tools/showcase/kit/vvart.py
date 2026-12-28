"""vvart.py: Ventilation Venture's pictures: the clean light rooms (objects taken out, cells mended) and the sprites out of the author's own Dev Room"""
import sys;sys.path[:0]=['C:/mvr_video/work/kit']
import numpy as np
from PIL import Image
import pixel
from kb import rects
from vvdata import OPEN
V='C:/mvr_video/yt/vv/';A=V+'art/'
def save(n,p):Image.fromarray(np.clip(p,0,255).astype(np.uint8)).save(A+n+'.png')
OBJ=dict(H1=rects((14,7,15,7),(83,3,83,3),(83,7,83,7),(6,10,8,12),(28,2,30,4),(79,2,81,4),(85,2,87,4),(61,10,61,12),(68,2,69,6),(77,10,77,12),(41,11,42,11),(45,11,46,11),(49,11,50,11),(63,3,66,4),(1,2,5,3),(0,0,6,1),(80,0,90,1),(82,2,84,2),(80,1,90,2)),
 H2=rects((16,3,16,3),(23,3,23,3),(30,3,30,3),(12,10,12,12),(18,10,18,12),(0,0,3,3),(31,10,31,12),(36,10,36,12)),
 T=rects((18,7,18,7),(2,23,2,23),(22,23,22,23),(14,41,14,41),(16,2,16,10),(8,21,8,26),(16,21,16,26),(10,16,15,16),(11,39,11,44),(0,0,25,1),(2,2,7,6),(17,3,23,5),(2,2,23,2),(3,21,3,21),(2,21,2,21),(18,21,23,21)),
 CP=rects((0,0,25,1),(0,0,1,4),(2,2,5,3),(18,2,23,2),(9,2,11,4),(14,2,16,4),(12,10,13,12),(0,0,0,14),(24,0,25,14)))
def room(m):
    z=np.load(V+m+'f.npz');L,D=z['L'].copy(),z['V'];h,w=L.shape[0]//16,L.shape[1]//16;L=L[:h*16,:w*16];D=D[:h*16,:w*16]
    dark=np.nanmax(D,2)<78                                    # the vents' black blocks: no help for the light picture
    n=np.isnan(L[...,0]);L[n]=np.minimum(D[n]/.503,255);bad=set()
    for y in range(h):
        for x in range(w):
            q=L[y*16:y*16+16,x*16:x*16+16];u=n[y*16:y*16+16,x*16:x*16+16]
            if np.isnan(q).any() or (u.mean()>.1 and np.abs(np.nanmean(D[y*16:y*16+16,x*16:x*16+16])-50)<14 and 2<=y<h-2):bad.add((x,y))
    L=np.nan_to_num(L)
    if m=='H1':
        L[7*16:15*16,32*16:38*16]=0;L[8*16:12*16,31*16+15:38*16+1]=0
        L[5*16:10*16,0:16]=L[5*16:10*16,4*16:5*16]
    if m=='H2':
        for x in range(5):
            for d in(3,39):L[7*16:8*16,(d+x)*16:(d+x+1)*16]=L[7*16:8*16,(21+x)*16:(22+x)*16]
    if m=='T':bad|=rects((0,0,25,1))
    if m=='H1':bad-=rects((0,5,0,9))
    mend(m,L,OBJ[m]|bad);lamps(m,L);L,k=pixel.clean(L,colours=26,near=5);print('  tiles',k);save(m,L);return L
SRC=[];LAMP=[]
def lamps(m,L):
    for x,y0,y1,src in dict(H1=[],H2=[(3,2,3,4),(39,2,2,3),(43,2,2,3)],T=[(3,21,21,23)],CP=[(3,2,4,10),(18,2,2,10),(22,2,3,10)])[m]:   # the striped posts go on up to the ceiling
        for y in range(y0,y1+1):L[y*16:y*16+16,x*16:x*16+16]=L[src*16:src*16+16,x*16:x*16+16]
    if not LAMP:q=L[2*16:3*16,10*16-4:12*16+4].copy();g=(q.min(2)>120)&(np.ptp(q,2)<16);LAMP.append((q,~g))
    q,k=LAMP[0]
    for x in dict(H1=[3,82.5],H2=[40.5],T=[5,12,19],CP=[4.5,12,19.5])[m]:
        X=int(x*16)-4;r=L[2*16:3*16,X:X+q.shape[1]];r[k]=q[k]
    if m=='T':X=19*16-4;r=L[21*16:22*16,X:X+q.shape[1]];r[k]=q[k]
def mend(m,L,todo):
    """open cells: plain wall next to them; frame cells: a frame cell with the same open/solid surroundings, in step with the 32 px repeat"""
    h,w=L.shape[0]//16,L.shape[1]//16;O=OPEN[m];cell=lambda B,x,y:B[y*16:y*16+16,x*16:x*16+16]
    side=lambda O,w,h,x,y:tuple((min(max(x+a,0),w-1),min(max(y+b,0),h-1)) in O for a,b in((-1,0),(1,0),(0,-1),(0,1),(-1,-1),(1,-1),(-1,1),(1,1)))
    red=lambda q:((q[...,0]>170)&(q[...,1]<110)).sum()
    here=(L,O,w,h,frozenset(todo));SRC.append(here);left=set(p for p in todo if p[0]<w and p[1]<h);S=[]
    for B,OO,ww,hh,no in SRC:
        for y in range(hh):
            for x in range(ww):
                if (x,y) in no:continue
                q=cell(B,x,y);op=(x,y) in OO
                if op and not((q.min(2)>100).mean()>.97 and q.mean()>172 and (np.ptp(q,2)<14).all()):continue
                if not op and (np.ptp(q,2).max()>40 or q.max()<20):continue
                S.append((B is L,op,side(OO,ww,hh,x,y),x,y,q.copy()))
    while left:
        n=lambda p:sum((p[0]+a,p[1]+b) not in left and 0<=p[0]+a<w and 0<=p[1]+b<h for a,b in((-1,0),(1,0),(0,-1),(0,1)))
        p=max(left,key=n);x,y=p;op=p in O;sd=side(O,w,h,x,y);R=[]
        for dx,dy,mi,hi in((-1,0,(slice(None),0),(slice(None),15)),(1,0,(slice(None),15),(slice(None),0)),(0,-1,(0,),(15,)),(0,1,(15,),(0,))):
            q=(x+dx,y+dy)
            if 0<=q[0]<w and 0<=q[1]<h and q not in left:R.append((mi,cell(L,*q)[hi]))
        C=[s for s in S if s[1]==op and (op or s[2]==sd)] or [s for s in S if s[1]==op]
        b=min(C,key=lambda s:sum(np.abs(s[5][mi]-e).mean() for mi,e in R)+(0 if s[0] else 3)+.05*(abs(s[3]-x)+abs(s[4]-y))+(6 if (s[3]-x)%2 else 0)+(6 if (s[4]-y)%2 else 0));cell(L,x,y)[:]=b[5];left.discard(p)
    print(m,'cells mended',len(todo))
def cut(f,x,y,w,h,near=26):
    p=f[y:y+h,x:x+w].astype(np.float32);bg=np.median(f[60:200,4:20].reshape(-1,3),0);a=np.abs(p-bg).max(2)>near;return np.dstack([p,a*255.])
def sprites():
    d=np.load(V+'d.npy',mmap_mode='r');f=np.median(np.stack([np.asarray(d[i]) for i in range(245,259)]),0);save('dev',f);bx=dict(green=(33,112,32,15),lamp=(33,136,32,8),round=(83,115,32,32),block=(129,113,32,32),face0=(174,110,38,38),face1=(222,110,38,38),face2=(270,110,38,38),exit=(368,112,33,18))
    for n,b in bx.items():save(n,cut(f,*b) if n!='block' else np.dstack([f[b[1]:b[1]+32,b[0]:b[0]+32],np.full((32,32),255.)]))
if __name__=='__main__':
    for m in('H1','H2','T'):room(m)
    sprites()
    b=np.load(V+'b.npy',mmap_mode='r');d=np.load(V+'d.npy',mmap_mode='r');c=np.median(np.stack([np.asarray(b[i]) for i in range(217,226)]),0).astype(np.float32);e=np.median(np.stack([np.asarray(d[i]) for i in range(268,284)]),0).astype(np.float32);C=c[:240,:416].copy();C=np.pad(C,((0,240-C.shape[0]),(0,416-C.shape[1]),(0,0)));C[:,:3]=0
    mend('CP',C,OBJ['CP']);lamps('CP',C);C,k=pixel.clean(C,colours=26,near=2.5);save('CP',C);save('cp0',C);save('end0',e)
    P=[Image.open(A+n+'.png').convert('RGB') for n in('H1','H2','T','cp0','end0','dev')];o=Image.new('RGB',(1460,1010),(60,0,60));o.paste(P[0],(0,0));o.paste(P[1],(0,245));o.paste(P[2],(1040,245));o.paste(P[3].resize((416,240)),(0,490));o.paste(P[4],(420,490));o.paste(P[5].resize((832,480),0).crop((0,60,832,340)),(0,735));o.save(V+'v9.png')
