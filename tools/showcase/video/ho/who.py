import sys,numpy as np,pickle,collections;sys.path.insert(0,'C:/mvr_video/work')
from ytspr import *
f,t,a,b,name,ox,oy=sys.argv[1:8];a,b=int(a),int(b);F=np.load(f,mmap_mode='r');z=np.load(t);P=z['p']-np.array([int(ox),int(oy)]);D=pickle.load(open('spr.pkl','rb'))
N=[n for n in('bee0','bee1','big0','big1','hound0','hound1')];TS=[];L=[]
for n in N:
    for fl in(0,1):TS.append(T(D[n][:,::-1] if fl else D[n]));L.append((n[:-1],fl))
R=[]
for i in range(a,b,3):
    p=P[i-int(z['a'])]
    for k,x,y,e in find(F[i],TS,30):R.append((i,L[k][0],L[k][1],x+TS[k].w/2+p[0],y+TS[k].h/2+p[1],e))
pickle.dump(R,open(f'who_{name}.pkl','wb'));tr=[]
for i,n,fl,x,y,e in R:
    for q in tr:
        if q['n']==n and i-q['i'][-1]<=24 and abs(q['x'][-1]-x)<26 and abs(q['y'][-1]-y)<26:q['i'].append(i);q['x'].append(x);q['y'].append(y);q['f'].append(fl);break
    else:tr.append(dict(n=n,i=[i],x=[x],y=[y],f=[fl]))
print(name,'|'.join(f"{q['n']} {q['i'][0]}-{q['i'][-1]} x{min(q['x'])/16:.1f}..{max(q['x'])/16:.1f} y{min(q['y'])/16:.1f}..{max(q['y'])/16:.1f} v{(q['x'][-1]-q['x'][0])/max(1,(q['i'][-1]-q['i'][0])):.1f}" for q in tr if len(q['i'])>4))
