"""kcomp.py <stage> <pos file> <map name> [xfix]: median map from the sharpest frames, four strips at a time"""
import numpy as np,sys,subprocess,warnings,os
warnings.simplefilter('ignore');R='C:/mvr_video/work/';st,pf,name=sys.argv[1:4];B=24
with np.load(f'{R}{st}/{pf}.npz') as z:I,X=z['i'],z['x'].astype(int)
W,H=X.max(0)+[426,240];sp=np.abs(np.diff(X,axis=0,prepend=X[:1])).sum(1);BX=list(range(0,W,B))
if len(sys.argv)>4:
    q=int(sys.argv[4]);F=np.load(f'{R}{st}/f.npy',mmap_mode='r');out=[]
    bs=BX[q*len(BX)//4:(q+1)*len(BX)//4];K=[k for k in range(len(I)) if X[k,0]<bs[-1]+B and X[k,0]+426>bs[0]];fr={};mk={}
    for k in K:
        a=np.asarray(F[I[k]]);m=np.ones((240,426),bool);m[:,:8]=0;m[:,417:]=0;m[8:42,12:76]=0;m[8:56,292:416]=0;m[10:44,192:232]=0
        if st in('ee','pi'):m[8:24,12:120]=0
        if int((a[196:218,30:396].min(2)>215).sum())>220:m[166:228,40:392]=0
        if st=='pa' and 86<=I[k]<=122:m[34:120,150:392]=0;m[220:236,:200]=0
        fr[k],mk[k]=a,m
    for by in range(0,H,B):
        for bx in bs:
            L=[]
            for k in sorted((k for k in K if X[k,0]<bx+B and X[k,0]+426>bx and X[k,1]<by+B and X[k,1]+240>by),key=lambda k:sp[k]):
                x,y=bx-X[k,0],by-X[k,1];x0,x1,y0,y1=max(0,x),min(426,x+B),max(0,y),min(240,y+B);b=np.full((B,B,3),np.nan,np.float32);m=mk[k][y0:y1,x0:x1]
                if not m.any():continue
                b[y0-y:y1-y,x0-x:x1-x]=np.where(m[...,None],fr[k][y0:y1,x0:x1],np.nan);L.append(b)
            if len(L)>44:L=[L[int(j)] for j in np.linspace(0,min(len(L),140)-1,44)]
            v=np.full((B,B,4),0,np.uint8)
            if L:A=np.stack(L);v[...,:3]=np.nan_to_num(np.nanmedian(A,0));v[...,3]=(~np.isnan(A[...,0])).sum(0)
            out.append((bx,by,v))
    np.savez(f'{R}{st}/s_{name}{q}.npz',p=np.array([o[:2] for o in out]),v=np.stack([o[2] for o in out]));sys.exit()
pr=[subprocess.Popen([sys.executable]+[__file__,st,pf,name,str(q)]) for q in range(4)];assert all(p.wait()==0 for p in pr)
M=np.zeros((H+B,W+B,4),np.uint8)
for q in range(4):
    f=f'{R}{st}/s_{name}{q}.npz'
    with np.load(f) as z:
        for (x,y),v in zip(z['p'],z['v']):M[y:y+B,x:x+B]=v
    os.remove(f)
np.save(f'{R}{st}/{name}.npy',M[:H,:W]);print(st,name,W,H,'never seen %.1f%%'%(100*(M[:H,:W,3]==0).mean()))
