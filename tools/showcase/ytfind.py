"""ytfind.py <frames> <track> <first> <last+1>: coins and pink coins on the tile grid, wherever a few frames show them"""
import sys,numpy as np,collections
F=np.load(sys.argv[1],mmap_mode='r');z=np.load(sys.argv[2]);a,b=int(sys.argv[3]),int(sys.argv[4]);P=z['p'][a-z['a']:b-z['a']];P=P-(np.array(list(map(int,sys.argv[5:7]))) if len(sys.argv)>6 else P.min(0))
Y=collections.Counter();R=collections.Counter()
for k in range(0,b-a):
    f=np.asarray(F[a+k]).astype(int);r,g,bl=f[...,0],f[...,1],f[...,2];yel=(r>225)&(g>205)&(bl<90);pink=(r>225)&(g>80)&(g<200)&(np.abs(g-bl)<26);dk=f.sum(2)<90;px,py=P[k]
    for ty in range(-(-py//16),(py+240)//16):
        for tx in range(-(-px//16),(px+416)//16):
            y,x=ty*16-py,tx*16-px
            if y<0 or x<0 or y+16>240 or x+16>416 or (y<60 and (x<76 or x>270 or 170<x<240)):continue
            q=yel[y:y+16,x:x+16];n=q.sum();c=dk[y:y+16,x:x+16];m=c[:, :3].sum()+c[:,13:].sum()
            if 14<=n<=110 and q[:, :3].sum()+q[:,13:].sum()<8 and q[1:4].any() and q[11:15].any() and 14<c.sum()<110 and m<34:Y[tx,ty]+=1
            p=pink[y:y+16,x:x+16];n=p.sum()
            if 30<n<130 and p[:, :3].sum()+p[:,13:].sum()<6 and (f[y:y+16,x:x+16].min(2)>228).sum()>8:R[tx,ty]+=1
print('coins',sorted((y,x,n) for (x,y),n in Y.items() if n>5));print('pink',sorted((y,x,n) for (x,y),n in R.items() if n>3))
