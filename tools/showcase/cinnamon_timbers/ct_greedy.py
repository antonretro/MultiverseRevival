"""explain what is left of the picture with more copies of the known pieces, drawn under the ones already placed"""
import numpy as np,pickle,ct_model as M,ct_layout as L
PLACES=PLACES0=pickle.load(open('places0.pkl','rb'))
from PIL import Image
W=np.asarray(Image.open('sharp_world.png')).astype(int);H,WW=W.shape[:2]
A=dict(pickle.load(open('kit_final.pkl','rb'))['art']);z=np.load('canopy1.npz');A['canopy']=z['p'];cx0,cy0=int(z['ox']),int(z['oy']);ch,cw=z['p'].shape[:2]
zz=np.load('cluster1.npz');A['cluster']=zz['p']
def cpos(X,Y,fx,fy):return (X+(131-cx0-cw if fx else cx0),Y+(30-cy0-ch if fy else cy0),fx,fy)
P={k:list(v) for k,v in PLACES.items() if k in A};P['canopy']=[cpos(*c) for c in((63,16,1,0),(956,0,0,0),(1452,16,0,0),(1535,194,1,1),(1628,0,0,0),(1900,0,0,0),(2028,32,0,0),(2140,0,0,0),(2303,0,1,0),(2444,194,0,1))]
P['cluster']=[(x-15 if fx else x-22,y,fx,fy) for x,y,fx,fy in PLACES0['cluster']]
P['bush']+=[(1247,211,1,0),(1422,0,1,1),(1551,0,1,1),(2413,211,0,0)];P['cluster']+=[(686,206,0,1)]
PRE=[('canopy',735,194,0,1),('canopy',1151,194,0,1),('canopy',1186,194,1,1)]
for c in PRE:P[c[0]].append(c[1:])
def orient(n,fx,fy):
    q=A[n];q=q[:,::-1] if fx else q;return q[::-1] if fy else q
def clip(x,y,h,w):return max(0,-y),min(h,H-y),max(0,-x),min(w,WW-x)
base=np.zeros((H,WW,3));M.tiles(base);tol=np.where((np.arange(WW)>1660)&(np.arange(WW)<2240),90,64)[None]
ok=np.abs(base-W).sum(2)<tol;cov=np.zeros((H,WW),bool);seen=W.sum(2)>3
def lay(n,x,y,fx,fy):
    q=orient(n,fx,fy);h,w=q.shape[:2];a,b,c,d=clip(x,y,h,w);m=(q[a:b,c:d,3]>0)&~cov[y+a:y+b,x+c:x+d];g=np.abs(q[a:b,c:d,:3]-W[y+a:y+b,x+c:x+d]).sum(2)<tol[:,x+c:x+d];return (slice(y+a,y+b),slice(x+c,x+d)),m,g
for n,l in P.items():
    if n in('sign','plant','fence'):continue
    for c in l:s,m,g=lay(n,*c);ok[s]=np.where(m,g,ok[s]);cov[s]|=m
FL=np.array([190,98,53])
def cand():
    for n,mx,my in(('cluster',8,8),('canopy',8,8),('swirl',8,8),('curl',8,8),('bush',8,8)):
        ph={}
        for x,y,fx,fy in P[n]:ph.setdefault(('x',fx),x%8);ph.setdefault(('y',fy),y%8)
        for fx in(0,1):
            for fy in(0,1):
                px=ph.get(('x',fx),ph.get(('x',1-fx)));py=ph.get(('y',fy))
                if py is None:continue
                h,w=A[n].shape[:2]
                for y in range(py-72,H,8):
                    if y+h<6 or (y>8 if (fy==0)!=(n=='bush') else y<166):continue
                    for x in range(px-128,WW-8,8):
                        if x+w>10:
                            a,b,c,d=max(0,x),min(WW,x+w),max(0,y),min(H,y+h)
                            if int((~ok[c:d,a:b]&seen[c:d,a:b]).sum())>60:yield n,x,y,fx,fy
C=list(cand());print(len(C),'candidates');gain={}
def val(c):
    s,m,g=lay(*c);o=ok[s];v=seen[s]&m;good=int((v&g&~o).sum());bad=int((v&~g).sum());return good-2*bad
import time;t0=time.time();added=[]
G=np.array([val(c) for c in C]);print('first pass',round(time.time()-t0,1))
while time.time()-t0<80 and len(added)<30:
    i=int(G.argmax())
    if G[i]<60:break
    c=C[i];added.append((int(G[i]),)+c);s,m,g=lay(*c);ok[s]=np.where(m,g,ok[s]);cov[s]|=m;P[c[0]].append(c[1:])
    for j in range(len(C)):
        if G[j]>0 and abs(C[j][1]-c[1])<200:G[j]=val(C[j])
print(added);pickle.dump(P,open('places2.pkl','wb'))
im=np.where(ok[...,None],W//4,W);im[~ok]=W[~ok];Image.fromarray(im.astype(np.uint8)).save('left.png')
b=Image.open('left.png');o=Image.new('RGB',(1376,3*484//1))
for k in range(2):o.paste(b.crop((k*1376,0,k*1376+1376,240)),(0,k*244))
o.crop((0,0,1376,488)).save('left.png')
