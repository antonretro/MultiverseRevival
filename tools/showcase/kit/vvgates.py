"""state of every fire gate over time (L = light room, V = vent side): is the gate burning? next to the switches' colour"""
import numpy as np
V='C:/mvr_video/yt/vv/';F={n:np.load(V+n+'.npy',mmap_mode='r') for n in 'abcd'}
G={'H1':dict(sw=[(83,7)],red=[(61,10),(69,3),(77,10)],blue=[]),'H2':dict(sw=[(16,3),(30,3)],red=[(12,10),(3,7),(5,7)],blue=[(18,10),(31,10)]),'T':dict(sw=[(18,7),(22,23),(14,41)],red=[(11,40),(11,42),(12,16)],blue=[(20,37),(5,27)])}
for m,g in G.items():
    P=np.load(V+m+'_pos.npz');A=np.concatenate([P['L'],P['V']]);x0,y0=A[:,2].min(),A[:,3].min();T=sorted([(a,b,c-x0,d-y0,k) for k in 'LV' for a,b,c,d in P[k]])
    for kind in('sw','red','blue'):
        for cx,cy in g[kind]:
            out=[];pr=None
            for n,i,x,y,k in T:
                X,Y=int(cx*16-x),int(cy*16-y)
                if X<4 or X>396 or Y<(38 if X<70 or X>285 else 20) or Y>222:continue
                q=np.asarray(F[chr(n)][i])[Y+1:Y+15,X+1:X+15].astype(int);r,gg,b=q.reshape(-1,3).mean(0)
                s=('ON' if r>gg*1.8 and b<r*.6 else 'OFF' if b>r*1.3 and b>120 else '-') if kind=='sw' else ('FIRE' if r>110 and r>b*1.7 else 'open')
                if (s,k)!=pr:out.append(f'{chr(n)}{i}{k}:{s}');pr=(s,k)
            print(m,kind,(cx,cy),' '.join(out)[:420])
