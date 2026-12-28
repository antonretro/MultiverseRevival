"""bbgrid.py: reads the maps cell by cell with the clean pieces -> grid.pkl {area: (cells, blocks)}, grid_<area>.txt, cmp_<area>.png (video above, pieces below)"""
import sys;sys.path[:0]=['C:/mvr_video/work/kit']
import numpy as np,pickle
from PIL import Image
from bbfind import lib,Y
DR=dict(mA_1=[(0,0),(110,4),(264,7),(392,8),(492,12),(1468,12.5)],mA_2=[(0,0)],mA_3=[(0,0),(700,0),(860,-1),(1100,-3),(1400,-6)],mA_4=[(0,0)],mB_5=[(0,0),(560,0),(700,-3),(860,-5),(1300,-5)],mB_6=[(0,0),(400,0),(600,-1),(2000,-1)],mB_7c=[(0,0),(400,-1),(1500,-1)])
CAVE=('mB_6','mB_7c')
CH=dict(gT='^',gB='v',gL='[',gR=']',gM='#',gTL='/',gTR='\\',gBL='(',gBR=')',gTl='/',sand='~',log='=',wall0='.',wall1=',',stone1='1',gold1='2',lump='o')
def grid(n):
    G=lib();z=np.load(Y+n+'.npz');m=z['m'].astype(np.float32);K=DR[n];phi=lambda x:np.interp(x,[k[0] for k in K],[k[1] for k in K]);H,W=m.shape[0]//16,m.shape[1]//16
    A=np.zeros((H*16,W*16,3),np.float32)
    for c in range(W):
        x=int(round(c*16+phi(c*16)));q=m[:H*16,max(0,x):x+16];A[:,c*16:c*16+q.shape[1]]=q
    T={k:G[k][...,:3].astype(np.float32) for k in('gT','gB','gL','gR','gM','gTL','gTR','gBL','gBR','sand','log','stone1','gold1','lump')};T['wall0']=G['wall'][:,:16,:3].astype(np.float32);T['wall1']=G['wall'][:,16:,:3].astype(np.float32)
    dead=A.reshape(H,16,W,16,3).transpose(0,2,1,3,4).max((2,3,4))<12
    def err(p,q):                                               # a one pixel slip across is allowed
        e=[]
        for s in(-1,0,1):d=np.abs(np.roll(p,s,1)-q)[:,1:-1].mean(2);e.append(np.percentile(d,70))
        return min(e)
    B=[];used=np.zeros((H,W),bool)
    for k,s in(('b8c',8),('b6c',6),('b4c' if n in CAVE else 'b4',4),('b2c' if n in CAVE else 'b2',2)):
        t=G[k][...,:3].astype(np.float32);R=[]
        for y in range(-s//2,H-s//2+1):
            for x in range(-s//2,W-s//2+1):
                y0,x0,y1,x1=max(0,y),max(0,x),min(H,y+s),min(W,x+s)
                if used[y0:y1,x0:x1].any():continue
                ok=~dead[y0:y1,x0:x1]
                if ok.sum()<max(2,s*s*.3):continue
                q=A[y0*16:y1*16,x0*16:x1*16];u=t[(y0-y)*16:(y1-y)*16,(x0-x)*16:(x1-x)*16];w=np.repeat(np.repeat(ok,16,0),16,1);best=99
                for sh in(-1,0,1):best=min(best,np.percentile(np.abs(np.roll(q,sh,1)-u).mean(2)[w],80))
                if best<22:R.append((best,x,y))
        for e,x,y in sorted(R):
            c=np.s_[max(0,y):y+s,max(0,x):x+s]
            if not used[c].any():used[c]=1;B.append((k,x,y,s,round(float(e),1)))
    g=np.full((H,W),' ')
    for y in range(H):
        for x in range(W):
            if used[y,x]:g[y,x]='B';continue
            if dead[y,x]:g[y,x]='?';continue
            q=A[y*16:y*16+16,x*16:x*16+16];E=sorted((err(q,t),k) for k,t in T.items())
            if E[0][0]<30:g[y,x]=CH[E[0][1]]
            else:
                r=q.reshape(-1,3);red=((r[:,0]>150)&(r[:,1]<110)&(r[:,2]<70)).mean();ye=((r[:,0]>190)&(r[:,1]>140)&(r[:,2]<80)).mean()
                if red>.35:g[y,x]='#'
                elif ye>.6:g[y,x]='~'
    return n,A,g,B
def draw(g,B,bg=(120,120,140)):
    G=lib();H,W=g.shape;o=Image.new('RGB',(W*16,H*16),bg);inv={}
    for k,c in CH.items():inv.setdefault(c,k)
    for y in range(H):
        for x in range(W):
            k=inv.get(g[y,x])
            if not k:continue
            p=G['wall'][:,(0 if k=='wall0' else 16):][:,:16] if k.startswith('wall') else G[k];q=Image.fromarray(p);o.paste(q,(x*16,y*16),q)
    for k,x,y,s,e in B:q=Image.fromarray(G[k]);o.paste(q,(x*16,y*16),q)
    return o
if __name__=='__main__':
    from concurrent.futures import ProcessPoolExecutor
    R={}
    with ProcessPoolExecutor(4) as ex:
        for n,A,g,B in ex.map(grid,list(DR)):
            R[n]=(g,B);v=Image.fromarray(A.astype(np.uint8));o=Image.new('RGB',(v.width,v.height*2+6));o.paste(v,(0,0));o.paste(draw(g,B),(0,v.height+6));o.save(Y+f'cmp_{n}.png');open(Y+f'grid_{n}.txt','w').write('\n'.join(''.join(r) for r in g));print(n,g.shape,len(B))
    pickle.dump(R,open(Y+'grid.pkl','wb'))
