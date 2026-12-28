"""lane.py <margin> <tick> : Gravity Insanity's last drop and the launch back up to the goal box, worked out backwards: every (place, speed) from which it still works -> pr/lane.json (keys)"""
import sys,os,json,msgpack,numpy as np
M=float(sys.argv[1]);T0=int(sys.argv[2]);TR=os.environ.get('TRACE','C:/mvr_video/work/pr/fr.trace')
L=[l.split() for l in open(TR)];X=[float(l[2]) for l in L];Y=[float(l[3]) for l in L]
b=open('C:/mvr_video/out/levels/Gravity Insanity (recreation).sfmb_map','rb').read();j=msgpack.unpackb(b[b.index(b'|')+1:],strict_map_key=False);s=j['SubStage'][3]
T={t['ID']:t for t in s.get('CustomEnemyTemplate') or j['CustomEnemyTemplate']}
A=[(e['X']-T[e['TemplateID']]['HitBoxWidth']/2,e['X']+T[e['TemplateID']]['HitBoxWidth']/2,e['Y']-T[e['TemplateID']]['HitBoxHeight'],e['Y']) for e in s['Enemy'] if 'Amp' in str(e.get('TemplateID'))]
HW,HH=6,15;N=26*16*4;XS=np.arange(N)/4;Q=22;R=np.arange(-Q,Q+1)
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
        d=int(round(max(-1.5,min(1.5,r*.07))*4*4))/4;d=int(round(max(-1.5,min(1.5,r*.07))*4))
        S[:,k]=np.roll(W[:,k],-d)
        if d>0:S[-d:,k]=False
        if d<0:S[:-d,k]=False
    o=S.copy();a=S[:,1:].copy();a[:,Q+18:]=False;o[:,:-1]|=a;a=S[:,:-1].copy();a[:,:Q-18]=False;o[:,1:]|=a;return o      # faster than 1.25 only what he brought along
# up
yu=[1998.];v=-10.67
while yu[-1]>85.4*16:yu.append(yu[-1]+v);v+=.01
V=np.zeros((N,len(R)),bool);V[(XS>=17.1*16)&(XS<=18.9*16)]=True;U=[V]
for t in range(len(yu)-1,0,-1):V=back(V,free(yu[t],yu[t-1]));U.append(V)
U=U[::-1];lx=XS[U[0].any(1)&(XS>14.7*16)&(XS<24.9*16)]/16;print('launch spots',(round(lx.min(),1),round(lx.max(),1),len(lx)) if len(lx) else None)
# down
yd=[Y[T0-1]];v=(Y[T0-1]-Y[T0-21])/20+.1
while yd[-1]<1999.5:v+=.01;yd.append(yd[-1]+v)
V=U[0].copy();V[(XS<14.75*16)]=False;Dn=[V]
for t in range(len(yd)-1,0,-1):V=back(V,free(yd[t],yd[t-1]));Dn.append(V)
Dn=Dn[::-1];x=int(round(X[T0-1]*4));q=int(round((X[T0-1]-X[T0-2])/.07));q=max(-Q,min(Q,q));k=q+Q;print('from',X[T0-1]/16,q,'works' if Dn[0][x,k] else 'NO',[ (round(XS[i]/16,2)) for i in np.nonzero(Dn[0].any(1))[0][::24]][:20])
if Dn[0][x,k]:
    P=[];o=[]
    for t,(yy,VV) in enumerate(((yd,Dn),(yu,U))):
        for i in range(1,len(yy)):
            c=[]
            for d in(0,-1,1):
                n=k+d
                if 0<=n<len(R):
                    nx=x+int(round(max(-1.5,min(1.5,R[n]*.07))*4))
                    if 0<=nx<N and VV[i][nx,n]:
                        room=VV[i][max(0,nx-24):nx+25,n].sum();c.append((room-(d!=0)*.5,d,nx,n))
            if not c:print('lost',t,i);break
            _,d,x,k=max(c);P.append(d);o.append(x/4)
    json.dump(dict(T0=T0,d=P,x=o,y=yd[1:]+yu[1:],down=len(yd)-1),open('C:/mvr_video/work/pr/lane.json','w'));print('land at',o[len(yd)-2]/16,'end',o[-1]/16)
