import sys,numpy as np,pickle;sys.path.insert(0,'C:/mvr_video/work')
from ytspr import *
f,t,a,b,name,step=sys.argv[1:7];a,b,step=int(a),int(b),int(step);F=np.load(f,mmap_mode='r');z=np.load(t);P=z['p'];D=pickle.load(open('spr.pkl','rb'))
TS=[];L=[]
for n in('rex0','rex1','bare0','egg2','shell','open','shut','base0','base1','pink0','pink1','orange0','orange1'):
    for fl in((0,1) if n[:3] in('rex','bar') else (0,)):TS.append(T(D[n][:,::-1] if fl else D[n]));L.append((n.rstrip('012'),fl))
R=[]
for i in range(a,b,step):
    p=P[i-int(z['a'])]
    for k,x,y,e in find(F[i],TS,34):R.append((i,L[k][0],L[k][1],x+TS[k].w/2+p[0],y+TS[k].h/2+p[1],e))
pickle.dump(R,open(f'who_{name}.pkl','wb'));print(name,len(R))
