"""reach.py <level file> [picture]: can an ordinary player get everywhere? No bounces, wall jumps, spin jumps or perfect timing:
a jump goes at most 4 tiles up and 5 across (one more per tile fallen), and the player is big, two tiles tall.
The search bot (route_search) proves that a level can be finished at all; this proves that a person can do it. Lists what is out of reach."""
import sys,zlib,base64,msgpack,collections
import numpy as np
from PIL import Image,ImageDraw
SOLID={25,1,2,178,160,161,162,163,33,3,4};SEMI={59};DEAD={83,85,99,101,82,98};UP,SIDE=4,5
RISE={}                                                              # creatures that rise and sink and can be stood on
def areas(f):
    m=msgpack.unpackb(open(f,'rb').read().split(b'|',1)[1],raw=False);RISE.clear();RISE.update({q.get('ID'):q for q in m.get('CustomEnemyTemplate') or [] if q.get('FlyStyle')==7 and q.get('FlyAngle') in(90,270) and q.get('CanPlayerStandOn')});L=[m]+(m.get('SubStage') or []);o={}
    for k,j in enumerate(L):
        W,H=j['MaxPage']*16,(j.get('MaxVerticalPage') or 1)*16;t=np.frombuffer(zlib.decompress(base64.b64decode(j['TileData'])),'<u2').reshape(H,W);o['' if k==0 else j['Name']]=(j,t)
    return o
class Grid:
    def __init__(s,j,t,extra=(),up=UP,side=SIDE,tall=2,on=0,leaf=1):
        s.leaf=leaf
        t=np.where(t==(183 if on else 178),25,np.where(t==(178 if on else 183),0,t));s.hive=set();s.lift=set()
        for o in j.get('Enemy') or []:                             # barrels that throw you up again
            q=str(o.get('TemplateID') or '')
            if 'Lift' in q:                                        # a lift: a floor anywhere along its rail
                top=o['Y']-14-(64 if 'Down' not in q else 0)
                for a in range(int(o['X']-20)//16,int(o['X']+20)//16+1):s.lift|={(a,int(top+k*16)//16-1) for k in range(5)}
            if q in RISE:                                          # blasters that rise and sink: a floor anywhere their top goes
                r=RISE[q];y=o['Y']-r['HitBoxHeight']-(r['FlyDistance'] if r['FlyAngle']==90 else 0);w=r['HitBoxWidth']/2-1
                for a in range(int(o['X']-w)//16,int(o['X']+w)//16+1):
                    for k in range(int(r['FlyDistance'])//16+1):
                        b=int(y+k*16)//16-1
                        if 0<=b<t.shape[0] and t[min(b+1,t.shape[0]-1),a] not in(82,98) and t[b,a]==0:s.lift|={(a,b)}
            if 'Barrel' in q or 'Flower' in q:
                x,y=o['X'],o['Y']-(36 if 'Barrel' in q else 14);w=64 if 'Floating' in q else 0
                for a in range(int(x-14)//16,int(x+14+w)//16+1):s.hive|={(a,int(y-1)//16),(a,int(y-1)//16+1)}   # its upper half throws
        s.t=t;s.h,s.w=t.shape;s.up,s.side,s.tall=up,side,tall;s.solid=np.isin(t,list(SOLID));s.semi=np.isin(t,list(SEMI|{64,152}));s.dead=np.isin(t,list(DEAD))
        for o in j.get('MapObject') or []:                       # pipes are solid; a pipe's mouth is an entry
            if o['Type']!=1001:continue
            d=o.get('Direction',5);n=o.get('Length',2);x,y=o['X'],o['Y'];up_=d in(4,5)
            for a in range(n):
                for b in(0,1):
                    X,Y={5:(x+b,y+a),4:(x+b,y-a),2:(x+a,y+b),3:(x+a,y+b)}.get(d,(x+b,y+a))
                    if 0<=X<s.w and 0<=Y<s.h:s.solid[Y,X]=1
    def free(s,x,y):
        if not 0<=x<s.w:return False
        return all(y-k<0 or (y-k<s.h and not s.solid[y-k,x]) for k in range(s.tall))
    def floor(s,x,y):return y+1<s.h and 0<=x<s.w and (s.solid[y+1,x] or (x,y) in s.lift or (s.semi[y+1,x] and not s.semi[y,x])) and not s.dead[y,x]
    def stand(s,x,y):return 0<=y<s.h and s.free(x,y) and s.floor(x,y)
    def near(s,x,y):
        L=[(abs(X-x)+abs(Y-y),X,Y) for X in range(int(x)-3,int(x)+4) for Y in range(int(y)-3,int(y)+4) if 0<=Y<s.h and s.stand(X,Y)];
        if L:return min(L)[1:]
        for Y in range(int(y),s.h):                              # out of a pipe that hangs: down to the first floor
            if s.stand(int(x),Y):return int(x),Y
        return None
    def hops(s,x,y):
        """every place one jump or one step off the edge leads to"""
        out=set();Q=collections.deque([(x,y,s.up+((x,y) in s.hive)*(1+((x,y+1) not in s.hive)),s.side,0)]);seen={}
        while Q:
            a,b,u,n,f=Q.popleft()
            if seen.get((a,b,u,f),-1)>=n:continue
            seen[a,b,u,f]=n
            if (a,b)!=(x,y) and (a,b) in s.hive:out.add((a,b))
            if (a,b)!=(x,y) and s.stand(a,b) and (f or b>=y or True):out.add((a,b))
            if not f and u and s.free(a,b-1):Q.append((a,b-1,u-1,n,0))
            if n:
                for d in(-1,1):
                    if s.free(a+d,b):Q.append((a+d,b,u,n-1,f))
            if b+1<s.h and (not s.floor(a,b) or s.t[b+1,a]==64) and s.free(a,b+1) and not s.dead[b+1,a]:Q.append((a,b+1,0,n+(b+1>y)*s.leaf,1))
        return out
def run(f,pic=None,**k):                                       # leaf=3: floats down with the raccoon tail
    A=areas(f);G={(n,on):Grid(j,t,on=on,**k) for n,(j,t) in A.items() for on in(0,1)};pts=collections.defaultdict(list)
    for n,(j,t) in A.items():
        for o in j.get('EventObject') or []:
            X,Y=o['X']/16,o['Y']/16-1
            if o['Type'] in(6018,6029,6001,6028):pts[n].append(({6018:'checkpoint',6028:'GOAL',6029:'GOAL',6001:'GOAL'}[o['Type']],int(X),int(Y),None))
            if o['Type']==6056:pts[n].append(('fall',int(X),int(Y),(o.get('StageName'),o.get('TargetIndex'),o.get('Index'),o.get('Width',2)/2)))
            if o['Type']==6062:pts[n].append(('button',int(X),int(Y),None))
            if o['Type']==6023:pts[n].append(('door',int(X),int(Y),(o.get('StageName') or n,o.get('PairIndex'))))
        for o in j.get('MapObject') or []:
            if o['Type']==1001:
                d=o.get('Direction',5);x,y,L=o['X'],o['Y'],o.get('Length',2);X,Y={2:(x-1,y+1),3:(x+L,y+1),4:(x,y+2),5:(x,y-1)}.get(d,(x,y-1));pts[n].append(('pipe',X,Y,(o.get('StageName') or n,'p',o.get('ExitIndex'),o.get('UseAsExitIndex'))))
    reach={n:set() for n in G};todo=[];p=A[''][0]['Design']['PlayBot'];s=G['',0].near(p['X']/16,p['Y']/16);todo.append((('',0),s));got=set()
    def enter(n,c):
        if c and c not in reach[n]:todo.append((n,c))
    while todo:
        N,c=todo.pop();n,on=N;Q=[c]
        while Q:
            q=Q.pop()
            if q in reach[N]:continue
            reach[N].add(q);Q+=[h for h in G[N].hops(*q) if h not in reach[N]]
        for i,(kind,X,Y,l) in enumerate(pts[n]):
            if (N,i) in got or not any((abs(X-a)<=l[3]+3 and b>4) if kind=='fall' else abs(X-a)<=1 and abs(Y-b)<=(3 if kind in('pipe','GOAL') else 1) for a,b in reach[N]):continue
            got.add((N,i));got.add((n,i))
            if kind=='button':
                for a,b in list(reach[N]):
                    if abs(X-a)<=1 and abs(Y-b)<=1:enter((n,1-on),(a,b))
            if kind=='fall' and l[0]:                              # a boundary warp: out of the bottom, into the next area
                for k2,X2,Y2,l2 in pts[l[0]]:
                    if k2=='fall' and not l2[0] and l2[2]==l[1]:enter((l[0],on),G[l[0],on].near(X2,max(1,Y2)))
            if kind=='door':
                for i2,(k2,X2,Y2,l2) in enumerate(pts[l[0]]):
                    if k2=='door' and l2[1]==l[1] and (l[0],i2)!=(n,i):enter((l[0],on),G[l[0],on].near(X2,Y2))
            if kind=='pipe' and l[2]:
                for k2,X2,Y2,l2 in pts[l[0]]:
                    if k2=='pipe' and l2[3]==l[2]:enter((l[0],on),G[l[0],on].near(X2,Y2))
    bad=[]
    for n,(j,t) in A.items():
        R=reach[n,0]|reach[n,1];g=G[n,0]
        for i,(k_,X,Y,l) in enumerate(pts[n]):
            if (n,i) not in got and not(k_=='pipe' and not l[2]) and not(k_=='fall' and not l[0]):bad.append(f'{k_}@{n or "main"}:{X},{Y}')
        co=[(o['Index']%t.shape[1],o['Index']//t.shape[1]) for o in j.get('Item') or []];miss=[c for c in co if not any(abs(c[0]-a)<=1 and -4<=c[1]-b<=1 for a,b in R)]
        st={(x,y) for y in range(g.h) for x in range(g.w) if g.stand(x,y) or G[n,1].stand(x,y)};lost=sorted({(x//4*4,y) for x,y in st-R if y>2})
        print(f'  {n or "main"}: {len(R&st)}/{len(st)} places, out of reach: items {miss} ground {lost[:40]}')
        if pic:
            z=8;im=Image.new('RGB',(g.w*z,g.h*z),(20,20,30));d=ImageDraw.Draw(im)
            for y in range(g.h):
                for x in range(g.w):
                    c=(120,120,130) if g.solid[y,x] else (230,40,20) if g.dead[y,x] else None
                    if c:d.rectangle((x*z,y*z,x*z+z-1,y*z+z-1),fill=c)
                    if g.semi[y,x]:d.rectangle((x*z,y*z,x*z+z-1,y*z+3),fill=(200,200,90))
                    if (x,y) in st:d.rectangle((x*z+2,y*z+2,x*z+5,y*z+5),fill=(40,220,80) if (x,y) in R else (255,60,200))
            for x,y in co:d.ellipse((x*z+1,y*z+1,x*z+6,y*z+6),outline=(255,220,0))
            for k_,X,Y,l in pts[n]:d.text((X*z,Y*z-6),k_[0],fill='white')
            im.save(pic.replace('.png',f'_{n or "main"}.png'))
    print(('A PERSON CAN FINISH IT' if not any('GOAL' in b for b in bad) else 'OUT OF REACH')+(': missing '+', '.join(bad) if bad else ''));return not bad
if __name__=='__main__':run(sys.argv[1],sys.argv[2] if len(sys.argv)>2 else None,**({'leaf':int(sys.argv[3])} if len(sys.argv)>3 else {}),**({'up':int(sys.argv[4])} if len(sys.argv)>4 else {}))
