import sys,numpy as np
from PIL import Image
f,t,a,b,o=sys.argv[1:6];a,b=int(a),int(b);F=np.load(f,mmap_mode='r');z=np.load(t);P=z['p'];A0=int(z['a']);L=int(sys.argv[6]) if len(sys.argv)>6 else 512
def bg(m):
    m=m.astype(int);r,g,bl=m[...,0],m[...,1],m[...,2];pink=(r>240)&(abs(g-205)<16)&(abs(bl-201)<16);green=(r<62)&(g>85)&(g<158)&(bl<75)&(g>r+60);blue=(r>140)&(r<235)&(g>r+6)&(bl>r+6)&(g>200);mint=(r>205)&(g>232)&(bl>215)
    dark=(abs(r-47)<9)&(abs(g-47)<9)&(abs(bl-47)<9);olive=(r>40)&(r<95)&(g>80)&(g<115)&(bl<22);return pink|green|blue|mint|dark|olive
hud=np.ones((240,416),bool);hud[8:44,8:72]=0;hud[8:58,286:412]=0;hud[8:46,186:234]=0;hud[-3:]=0;hud[:3]=0;hud[190:236,:]&=True
def make(r,ry,step,drift=0.):
    H=240+int(np.ptp(P[a-A0:b-A0,1])*ry)+1;S=[np.zeros((H,L)) for _ in range(3)];Q=[np.zeros((H,L)) for _ in range(3)];N=np.zeros((H,L));y0=P[a-A0:b-A0,1].min()
    for i in range(a,b,step):
        f=np.asarray(F[i]);k=bg(f)&hud;px,py=P[i-A0];ys,xs=np.nonzero(k);X=(xs+int(round(px*r+drift*(i-a))))%L;Y=ys+int(round((py-y0)*ry));v=f[ys,xs].astype(float)
        np.add.at(N,(Y,X),1)
        for c in range(3):np.add.at(S[c],(Y,X),v[:,c]);np.add.at(Q[c],(Y,X),v[:,c]**2)
    ok=N>4;va=sum(Q[c][ok]/N[ok]-(S[c][ok]/N[ok])**2 for c in range(3)).mean();return va,np.dstack([S[c]/np.maximum(N,1) for c in range(3)]),N
if __name__=='__main__':
    R=[]
    for r in(0,.125,.25,.375,.5,.625,.75,1):R.append((round(make(r,1,14)[0],1),r))
    print(o,sorted(R)[:4]);r=min(R)[1]
    for ry in(0,.5,1):print(' ry',ry,round(make(r,ry,14)[0],1))
