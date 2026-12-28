"""lane.py <margin> <tick> : Gravity Insanity's last drop and the launch back up to the goal box, worked out backwards: every (place, speed) from which it still works -> pr/lane.json (keys)"""
import sys,os,json,msgpack,numpy as np
M=3.;T0=2240;TR=os.environ.get('TRACE','C:/mvr_video/work/pr/fr.trace')
L=[l.split() for l in open(TR)];X=[float(l[2]) for l in L];Y=[float(l[3]) for l in L]
b=open('C:/mvr_video/out/levels/Gravity Insanity (recreation).sfmb_map','rb').read();j=msgpack.unpackb(b[b.index(b'|')+1:],strict_map_key=False);s=j['SubStage'][3]
T={t['ID']:t for t in s.get('CustomEnemyTemplate') or j['CustomEnemyTemplate']}
A=[(e['X']-T[e['TemplateID']]['HitBoxWidth']/2,e['X']+T[e['TemplateID']]['HitBoxWidth']/2,e['Y']-T[e['TemplateID']]['HitBoxHeight'],e['Y']) for e in s['Enemy'] if 'Amp' in str(e.get('TemplateID'))]
HW,HH=6,15;N=26*16*4;XS=np.arange(N)/4;Q=18;R=np.arange(-Q,Q+1)
def free(y,y1,top=False):
    f=(XS>=86)&(XS<=(24.9*16 if min(y,y1)>77*16 else 19.9*16+80*0))
    if 70.9*16<y<73.01*16+HH:f&=(XS-HW>=9*16-.1)
    for a,b_,c,d in A:
        if max(y,y1)+M>c and min(y,y1)-HH-M<d:f&=~((XS+HW+M>a)&(XS-HW-M<b_))
    return f
def back(V,f):
    """states before the tick from which one key leads into V"""
    W=V&f[:,None];S=np.zeros_like(W)
    for k,r in enumerate(R):                                    # after the key he has speed r and moves by it
        d=int(round(max(-1.25,min(1.25,r*.07))*4*4))/4;d=int(round(max(-1.25,min(1.25,r*.07))*4))
        S[:,k]=np.roll(W[:,k],-d)
        if d>0:S[-d:,k]=False
        if d<0:S[:-d,k]=False
    o=S.copy();o[:,:-1]|=S[:,1:];o[:,1:]|=S[:,:-1];return o

def up(A_):
    global A;A=A_
    yu=[1998.];v=-10.67
    while yu[-1]>85.4*16:yu.append(yu[-1]+v);v+=.01
    V=np.zeros((N,len(R)),bool);V[(XS>=17.1*16)&(XS<=18.9*16)]=True
    for t in range(len(yu)-1,0,-1):V=back(V,free(yu[t],yu[t-1]))
    lx=XS[V.any(1)&(XS>14.75*16)&(XS<24.8*16)]/16;return (round(lx.min(),1),round(lx.max(),1),round(len(lx)/64,2)) if len(lx) else None
B=[a for a in A if 84*16<a[3]<126*16];print('all',up(B),len(B))
low=[a for a in B if a[1]>13*16]
for a in low:
    r=up([b for b in B if b!=a])
    if r:print('without',[round(q/16,1) for q in a],r)
import itertools
for a,c in itertools.combinations(low,2):
    r=up([b for b in B if b not in(a,c)])
    if r and r[2]>1.2:print('without two',[round(q/16,1) for q in a[:1]+a[3:]],[round(q/16,1) for q in c[:1]+c[3:]],r)
