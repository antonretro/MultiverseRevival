"""state of every block cell over time: ON red, OFF blue, ? moving, used = flat orange"""
import numpy as np
V='C:/mvr_video/yt/vv/';F={n:np.load(V+n+'.npy',mmap_mode='r') for n in 'abcd'}
C={'H1':[(14,7),(15,7),(83,3),(83,7)],'H2':[(16,3),(23,3),(30,3)],'T':[(18,7),(14,15),(2,23),(22,23),(14,41)]}
for m,L in C.items():
    P=np.load(V+m+'_pos.npz');A=np.concatenate([P['L'],P['V']]);x0,y0=A[:,2].min(),A[:,3].min();T=sorted([(a,b,c-x0,d-y0,k) for k in 'LV' for a,b,c,d in P[k]])
    for cx,cy in L:
        out=[];pr=None
        for n,i,x,y,k in T:
            X,Y=cx*16-x,cy*16-y
            if X<4 or X>396 or Y<(38 if X<70 or X>285 else 20) or Y>222:continue
            q=np.asarray(F[chr(n)][i])[Y+1:Y+15,X+1:X+15].astype(int);r,g,b=q.reshape(-1,3).mean(0);sd=q[2:-2,2:-2].std((0,1)).mean()
            s='ON' if r>g*1.8 and b<r*.6 else 'OFF' if b>r*1.3 and b>120 else 'used' if r>200 and sd<12 else '?' if r>150 and b<r*.75 else 'none' if sd<30 else 'other'
            if (s,k)!=pr:out.append(f'{chr(n)}{i}{k}:{s}');pr=(s,k)
        print(m,(cx,cy),' '.join(out)[:600])
