"""fall.py: a way through Gravity Insanity's drop, worked out: his height over time is fixed (gravity .01), only left / right is free. Prints a key plan."""
import re,sys,json,msgpack,numpy as np
M=float(sys.argv[1]) if len(sys.argv)>1 else 2.;T0=int(sys.argv[2]) if len(sys.argv)>2 else 2240
L=[l.split() for l in open(__import__('os').environ.get('TRACE','C:/mvr_video/work/pr/gz3.trace'))];X=[float(l[2]) for l in L];Y=[float(l[3]) for l in L]
b=open('C:/mvr_video/out/levels/Gravity Insanity (recreation).sfmb_map','rb').read();j=msgpack.unpackb(b[b.index(b'|')+1:],strict_map_key=False);s=j['SubStage'][3]
T={t['ID']:t for t in s.get('CustomEnemyTemplate') or j['CustomEnemyTemplate']}
A=[(e['X']-T[e['TemplateID']]['HitBoxWidth']/2,e['X']+T[e['TemplateID']]['HitBoxWidth']/2,e['Y']-T[e['TemplateID']]['HitBoxHeight'],e['Y']) for e in s['Enemy'] if 'Amp' in str(e.get('TemplateID'))]
k=[q for q in s if 'ile' in q];print(k);G=None
for q in k:
    v=s[q]
    if isinstance(v,(list,bytes)):print(q,type(v),len(v),str(v[:2])[:150])
HW,HH=6,float(sys.argv[3]) if len(sys.argv)>3 else 15
import base64,zlib
g=np.frombuffer(zlib.decompress(base64.b64decode(s['TileData'])),'<u2');w=s['MaxPage']*26 if len(g)%(s['MaxPage']*26)==0 and s['MaxPage']*26*16*s['MaxVerticalPage']<=len(g)*2 else 0
for q in(w,s['MaxPage']*16,s['MaxPage']*26,s['MaxPage']*32):
    if q and len(g)%q==0:print('grid',q,len(g)//q)
W=int(__import__('os').environ.get('GW','0')) or w;GR=g.reshape(-1,W);SO=GR==25
for r in range(70,75):print(r,''.join('#' if q==25 else ('.' if q==0 else 'o') for q in GR[r]))
def solid(x,y):
    a,b_=int((x-HW+.01)//16),int((x+HW-.01)//16);c,d=int((y-HH)//16),int((y-.01)//16);d=min(d,SO.shape[0]-1);return SO[c:d+1,max(0,a):b_+1].any()
if len(sys.argv)>4:pass
# y over time from the trace, then on by gravity
y=list(Y[:T0]);vy=(Y[T0+20]-Y[T0])/20 if False else None
yy=Y[T0-1];v=0.
ys=Y[T0-1:];
v=ys[-1]-ys[-2]
v=(ys[-1]-ys[-21])/20+.1
while ys[-1]<124.5*16:v+=.01;ys.append(ys[-1]+v)
print('ticks',len(ys),'last v',v)
VX=np.arange(-22,23)*.07;NX=30*16
W0,W1=0,9999
S={};x0=X[T0-1];v0=X[T0-1]-X[T0-2];cur={(round(x0*4),int(round(v0/.07))):None};H=[cur]
def hit(x,y,m):
    for a,b_,c,d in A:
        if x+HW+m>a and x-HW-m<b_ and y+m>c and y-HH-m<d:return True
    return False
import functools
for t in range(1,len(ys)):
    n={};c={}
    for (x,q),_ in cur.items():
        for d in(-1,0,1):
            r=q+d if abs(q+d)<=18 or abs(q+d)<abs(q) else q
            if d==0 and q:r=q-(1 if q>0 else -1) if False else q
            X2=x/4+max(-1.25,min(1.25,r*.07));
            if solid(X2,ys[t]):
                if solid(x/4,ys[t]):continue
                X2=x/4;r=0
            X2=min(max(X2,W0),W1)
            if X2 in(W0,W1):r=0
            k2=(round(X2*4),r)
            if k2 in n:continue
            h=c.get(k2[0])
            if h is None:h=c[k2[0]]=hit(X2,ys[t],M)
            if not h:n[k2]=((x,q),d)
    if not n:print('blocked at',t+T0,'row',round(ys[t]/16,1),'reached x',sorted({round(a[0]/64,1) for a in cur})[:1],sorted({round(a[0]/64,1) for a in cur})[-1:]);break
    cur=n;H.append(n)
else:
    print('through! ends',sorted({round(a[0]/64) for a in cur}))
    e=min(cur,key=lambda a:abs(a[0]/64-10));P=[];o=[]
    for h in H[:0:-1]:o.append(e[0]/4);p,d=h[e];P.append(d);e=p
    P=P[::-1];o=o[::-1];json.dump(dict(T0=T0,d=P,x=o,y=ys[1:]),open('C:/mvr_video/work/pr/fall.json','w'));print([(round(a/16,1),round(b/16,1)) for a,b in zip(o[::12],ys[1::12])])
