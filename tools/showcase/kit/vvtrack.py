"""vvtrack.py <out> <file:first:last> ...: Ventilation Venture. The camera moves in whole pixels both ways and the art is sharp, so every frame is laid on the growing map; the map is the median colour"""
import sys,os,numpy as np
VERT='VERT' in os.environ
from PIL import Image
V='C:/mvr_video/yt/vv/';o=sys.argv[1];H,W=1400,2400;OX,OY=1000,600;T0=36
S=np.zeros((H,W),np.float32);N=np.zeros((H,W),np.uint8);bad=0;Fr=[];P=[];x=y=0;vx=vy=0;B=np.zeros((H,W,3),np.uint8)
def g(f):return f.astype(np.float32).sum(2)/3
def cost(q,x,y):
    n=N[OY+y+T0:OY+y+236:3,OX+x+4:OX+x+412:3]>0;d=np.minimum(np.abs(S[OY+y+T0:OY+y+236:3,OX+x+4:OX+x+412:3]-q[T0:236:3,4:412:3]),60);return d[n].mean()+6*(~n).mean() if n.mean()>.25 else 99
for a in sys.argv[2:]:
    n,i0,i1=a.split(':');F=np.load(V+n+'.npy',mmap_mode='r')
    FIND=14 if P else 0;k0=len(P)
    for i in range(int(i0),int(i1)):
        f=np.asarray(F[i]);q=g(f)
        if q[40:].mean()<20:continue
        if P and i<int(i0)+FIND:      # a new visit: he may come out anywhere on the map
            ys,xs=np.nonzero(N);X=range(xs.min()-OX-200,xs.max()-OX-200,4);Y=range(ys.min()-OY-T0-(100 if VERT else 0),ys.max()-OY-200+(100 if VERT else 0),4) if VERT else (0,)
            q4=q[T0:236:12,4:412:12];C=[]
            for yy in Y:
                for xx in X:
                    n4=N[OY+yy+T0:OY+yy+236:12,OX+xx+4:OX+xx+412:12]>0
                    if n4.mean()<.3:continue
                    C.append((np.minimum(np.abs(S[OY+yy+T0:OY+yy+236:12,OX+xx+4:OX+xx+412:12]-q4),60)[n4].mean()+4*(~n4).mean(),xx,yy))
            best=(99,x,y)
            for _,xx,yy in sorted(C)[:30]:
                for ddy in((-2,0,2) if VERT else (0,)):
                    for ddx in(-3,-2,-1,0,1,2,3):
                        k=cost(q,xx+ddx,yy+ddy)
                        if k<best[0]:best=(k,xx+ddx,yy+ddy)
            if VERT:
                for ddy in(-1,1):
                    k=cost(q,best[1],best[2]+ddy)
                    if k<best[0]:best=(k,best[1],best[2]+ddy)
            if best[0]<11:x,y=best[1:];FIND=0
            else:continue
        elif P:
            best=(99,x,y);R=48
            for dy in range(-R,R+1,4):
                for dx in range(-R,R+1,4):
                    c=cost(q,x+dx,y+dy)+.01*(abs(dx)+abs(dy))
                    if c<best[0]:best=(c,x+dx,y+dy)
            for r in(2,1):
                c,bx,by=best
                for dy in(-r,0,r):
                    for dx in(-r,0,r):
                        k=cost(q,bx+dx,by+dy)
                        if k<best[0]:best=(k,bx+dx,by+dy)
            c,x,y=best
            if c>16:bad+=1;continue
        P.append((n,i,x,y));s=slice(OY+y+T0,OY+y+240),slice(OX+x+3,OX+x+415);new=N[s]==0;S[s]=np.where(new,q[T0:,3:415],S[s]*.8+q[T0:,3:415]*.2);N[s]=1;Fr.append(f)
print('visits',[(n,i,x,y) for j,(n,i,x,y) in enumerate(P) if j==0 or P[j-1][0]!=n or i-P[j-1][1]>3])
A=np.array([(p[2],p[3]) for p in P]);m=A.min(0);A=A-m;h,w=240+A[:,1].max(),416+A[:,0].max();M=np.zeros((h,w,3),np.uint8)
for y0 in range(0,h,60):
    L=[]
    for f,(x,y) in zip(Fr,A):
        if y+240<=y0 or y+T0>=y0+60:continue
        b=np.full((60,w,3),np.nan,np.float32);a0,a1=max(y0,y+T0),min(y0+60,y+240)
        if a1>a0:b[a0-y0:a1-y0,x+3:x+415]=f[a0-y:a1-y,3:415]
        L.append(b)
    if L:
        import warnings;warnings.simplefilter('ignore');z=np.nanmedian(np.stack(L[::max(1,len(L)//40)]),0);M[y0:y0+60]=np.nan_to_num(z)[:h-y0]
Image.fromarray(M).save(V+o+'.png');np.savez(V+o+'.npz',P=A,I=np.array([(ord(p[0]),p[1]) for p in P]));print(o,'lost',bad,M.shape,A[::max(1,len(A)//10)].tolist())
