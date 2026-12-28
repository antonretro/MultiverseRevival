"""vvfit.py: every fire bar's track per map and world: standing/lying bars that glide, and turning ones"""
import subprocess,re,sys
from collections import defaultdict
import numpy as np
T0=dict(a=17,b=72,c=118,d=172)
for m in('H1','H2','T'):
    for k in 'LV':
        O=[]
        for l in subprocess.run([sys.executable,'C:/mvr_video/work/kit/vvbars.py',m,k,'1'],capture_output=True,text=True).stdout.splitlines():
            n,i=l[0],int(l[1:l.index(':')]);t=(T0[n]+i/5)*60
            for x,y,L,a in re.findall(r'\((-?[\d.]+),(-?[\d.]+)\) L([\d.]+) (\d+)',l):O.append((t,float(x),float(y),float(L),int(a)))
        G=defaultdict(list)
        for t,x,y,L,a in O:
            o='v' if 80<=a<=100 else 'h' if a<=10 or a>=170 else 't'
            G[o].append((t,x,y,L,a))
        for o,j in(('v',2),('h',1)):
            R=sorted(G[o],key=lambda r:r[j]);C=[]
            for r in R:
                for c in C:
                    if abs(np.median([q[j] for q in c])-r[j])<.7 and any(abs(q[3-j]-r[3-j])<3 for q in c):c.append(r);break
                else:C.append([r])
            for c in C:
                if len(c)<5:continue
                c.sort();q=np.array(c);u=q[:,3-j];dt=np.diff(q[:,0]);v=np.abs(np.diff(u))[dt<13]*16/12;L=np.percentile(q[:,3],80);b=np.median(q[q[:,3]>L-.6][:,j])
                print(m,k,o,'line %.1f len %.1f'%(b,L),'n',len(c),'from %.1f to %.1f'%(u.min(),u.max()),'px/tick %.2f'%np.median(v[v>.1]) if (v>.1).any() else 'still','t0 %d at %.1f'%(q[0,0],u[0]))
        if G['t']:print(m,k,'turning',len(G['t']),[tuple(round(z,1) for z in r) for r in G['t'][:6]])
