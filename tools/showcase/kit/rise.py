"""rise.py: from the red field at the bottom up to the goal box: which launch spots work. (was fall.py) Gravity Insanity's drop, worked out: his height over time is fixed (gravity .01), only left / right is free. Prints a key plan."""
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

def hit(x,y,m,y1):
    """touched between feet y and y1 (this tick and the last)"""
    for a,b_,c,d in A:
        if x+HW+m>a and x-HW-m<b_ and max(y,y1)+m>c and min(y,y1)-HH-m<d:return True
    return False
ys=[1998.];v=-10.67
while ys[-1]>85*16-10:ys.append(ys[-1]+v);v+=.01
print(len(ys),'ticks up')
ok={}
for x0 in range(int(14.6*16),int(24.6*16),3):
    for r0 in range(-18,19,6):
        cur={(x0*4,r0):None};H=[cur]
        for t in range(1,len(ys)):
            n={}
            for (x,q),_ in cur.items():
                for d in(-1,0,1):
                    r=q+d if abs(q+d)<=18 else q;X2=x/4+r*.07;k2=(round(X2*4),r)
                    if k2 in n or hit(X2,ys[t],M,ys[t-1]) or X2<86 or X2>24.6*16:continue
                    n[k2]=((x,q),d)
            cur=n;H.append(n)
            if not n:break
        g=[e for e in cur if 17*16-4<=e[0]/4<=19*16+4]
        if len(H)==len(ys) and g:
            e=min(g,key=lambda e:abs(e[0]/4-18*16));P=[];o=[]
            for h in H[:0:-1]:o.append(e[0]/4);p,d=h[e];P.append(d);e=p
            ok[x0,r0]=(P[::-1],o[::-1])
print(sorted((round(a/16,1),b) for a,b in ok))
import pickle;pickle.dump(ok,open('C:/mvr_video/work/pr/rise.pkl','wb'))
