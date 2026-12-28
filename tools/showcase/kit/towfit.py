"""towfit.py: finds blocks, logs, coins and plants in the dark tower's frames (light evened out), chains the frames by what they share -> tow.pkl {(piece,col,row): votes}"""
import sys;sys.path[:0]=['C:/mvr_video/work/kit']
import numpy as np,pickle
from scipy.ndimage import gaussian_filter,maximum_filter
from scipy.signal import fftconvolve as F
from concurrent.futures import ProcessPoolExecutor
from collections import Counter
from bbfind import lib,Y
def flat(g):
    g=g-gaussian_filter(g,7);return g/np.sqrt(gaussian_filter(g*g,14)+6)
def job(i):
    q,r=divmod(i,330);f=np.asarray(np.load(Y+f'bb{q}.npy',mmap_mode='r')[r]).astype(np.float32).max(2);f=flat(f);f[:34,:75]=0;f[:22,290:]=0;f[8:42,190:226]=0;G=lib();R=[]
    for k,th in(('b6c',.42),('b4',.45),('b2',.5),('log',.62),('ball',.6),('cactR',.55),('hangS',.6),('hangL',.6),('upS',.6),('upL',.6),('gold1',.6)):
        p=G[k];g=p[...,:3].astype(np.float32).max(2);a=(p[...,3]>0).astype(np.float32);h,w=g.shape;t=np.pad(g*a,12);t=flat(t)[12:-12,12:-12]*a;P=np.pad(f,((h-8,h-8),(0,0)));n=np.sqrt((t*t).sum());C=F(P,t[::-1,::-1],'valid');E=np.sqrt(np.maximum(F(P*P,a[::-1,::-1],'valid'),1));C=C/(E*n);C[F(np.pad(np.ones_like(f),((h-8,h-8),(0,0))),a[::-1,::-1],'valid')<a.sum()*.55]=0
        if k[0]=='b' and k!='ball' or k in('log','gold1'):M=np.zeros_like(C);M[:,::16]=C[:,::16];C=M
        while 1:
            y,x=np.unravel_index(C.argmax(),C.shape)
            if C[y,x]<th:break
            R.append((k,int(x),int(y)-(h-8),round(float(C[y,x]),2)));C[max(0,y-9):y+10,max(0,x-9):x+10]=0
    return i,R
if __name__=='__main__':
    I=list(range(935,1741,7))
    with ProcessPoolExecutor(4) as ex:D=dict(ex.map(job,I,chunksize=4))
    pickle.dump(D,open(Y+'towraw.pkl','wb'));V=Counter();S={};off={};o=0;prev=None
    for i in I:                                                 # each frame against everything placed so far
        if not D[i]:continue
        if prev is not None:
            c=Counter()
            for k,x,y,s in D[i]:
                for (K,X,Yy),v in S.items():
                    if K==k and abs(X-x)<3:
                        d=Yy-y
                        if abs(d-o)<70:c[d]+=min(v,4)*s
            if c:
                best=max(c,key=lambda d:c[d]+.6*(c.get(d-1,0)+c.get(d+1,0)));o=best
        off[i]=o;prev=i
        for k,x,y,s in D[i]:
            q=next((z for z in S if z[0]==k and abs(z[1]-x)<3 and abs(z[2]-(y+o))<3),None)
            S[q or (k,x,y+o)]=S.get(q or (k,x,y+o),0)+1
    b=[z for z in S if z[0] in('b4','b2','log') and S[z]>4];ph=Counter(z[2]%16 for z in b).most_common(3);print('phase',ph);p=ph[0][0];pickle.dump((S,off,p),open(Y+'tow.pkl','wb'))
    for z in sorted(S,key=lambda z:(round((z[2]-p)/16),z[1])):
        if S[z]>3:print(z[0],round(z[1]/16,1),round((z[2]-p)/16,2),S[z],end=' | ')
