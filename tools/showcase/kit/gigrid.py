"""gigrid.py: what every 16 px cell of Gravity Insanity is: # wall, b blue field, r red field, . dark room, ? unseen or something in front -> grid.npz, printed"""
import numpy as np
Y='C:/mvr_video/yt/gi/';OX=2;R={}
for n in('M1','M2','M3','M4','M5','M6','B1'):
    m=np.load(Y+n+'.npz')['m'];h,w=m.shape[0]//16,(m.shape[1]-OX)//16;w=26;G=np.full((h,w),'?')
    m=np.pad(m,((0,0),(0,16),(0,0)))
    for y in range(h):
        for x in range(w):
            c=m[y*16:y*16+16,OX+x*16:OX+x*16+16].astype(int);ok=c[...,3]>0
            if ok.mean()<.3:continue
            r,g,b=(c[...,i][ok] for i in range(3));mx=np.maximum(np.maximum(r,g),b);mn=np.minimum(np.minimum(r,g),b)
            red=((r>g+45)&(r>b+45)&(g<110)).mean();blue=((b>r+38)&(b>g+38)).mean();dark=((g>=r+8)&(b>=r+8)&(mx<125)).mean();grey=((mx-mn<14)).mean();steel=((b>r+22)&(g>r+8)&(b-g<52)&(mx>70)).mean()
            v=dict(r=red*1.2,b=blue*1.2,W=max(grey,steel) if n!='B1' else steel+.5*((mx<30).mean()),D=dark)
            k=max(v,key=v.get);G[y,x]={'r':'r','b':'b','W':'#','D':'.'}[k] if v[k]>.3 else '?'
    R[n]=G;print(n,G.shape);[print(f'{y:3}',''.join(q)) for y,q in enumerate(G)]
np.savez(Y+'grid.npz',**R)
