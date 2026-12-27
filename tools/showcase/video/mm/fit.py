import sys,numpy as np,pickle;sys.path.insert(0,'mm')
from rock import rock
G=pickle.load(open('mm/pieces.pkl','rb'))
def W(*L):return {(x,y) for x0,y0,x1,y1 in L for x in range(x0,x1+1) for y in range(y0,y1+1)}
GR=dict(A=W((0,0,17,0),(0,0,1,4),(0,11,1,14),(18,0,25,4),(28,0,39,2),(26,0,27,2),(8,7,13,14),(14,11,17,14),(24,13,31,14),(36,7,39,12),(44,9,47,14),(48,11,55,14),(56,13,59,14),(48,0,55,2),(56,0,57,1),(58,0,73,0),(60,7,63,14),(64,8,67,14),(68,9,71,14),(78,9,81,14),(82,10,85,14),(86,11,89,14),(90,13,91,14),(92,13,99,14),(74,0,75,2),(76,0,83,2),(84,0,91,4),(92,0,93,4),(94,0,97,6),(98,0,109,0),(110,0,111,14),(104,5,111,14)),
 B=W((0,0,3,2),(4,0,7,6),(0,5,1,14),(2,13,9,14),(8,0,75,0),(18,5,21,14),(26,0,27,8),(28,5,33,8),(34,0,35,8),(26,13,35,14),(40,0,43,4),(40,9,47,14),(70,7,75,14),(74,0,75,14)),
 C=W((0,0,1,14),(0,0,25,0),(14,0,17,6),(4,13,5,14),(8,13,17,14),(10,11,17,14),(18,13,25,14),(24,0,25,14)),
 D=W((0,0,1,28),(4,0,5,0),(8,0,33,0),(2,11,9,28),(10,7,13,28),(20,5,25,8),(26,0,33,8),(34,0,37,12),(38,0,55,10),(56,0,57,18),(52,15,55,18),(58,0,65,18),(20,13,29,28),(34,17,37,28),(42,17,43,28),(58,23,65,28),(66,27,73,28),(78,25,79,28),(88,23,93,28),(94,0,94,28),(66,0,73,14),(74,0,83,16),(84,0,93,14)),
 E=W((0,13,3,14),(6,13,13,14),(20,13,25,14)),R=W((0,13,25,14)))
def pick(n):                                   # n(dx,dy) -> bool; place in the 96x32 block of tiles, None = plain middle
    u,d,l,r=n(0,-1),n(0,1),n(-1,0),n(1,0)
    if not u and not l:return 0,0
    if not u and not r:return 16,0
    if not d and not l:return 0,16
    if not d and not r:return 16,16
    if not u:return 32,0
    if not d:return 32,16
    if not r:return 48,0
    if not l:return 48,16
    for dx,dy,p in((-1,-1,(64,0)),(1,-1,(80,0)),(-1,1,(64,16)),(1,1,(80,16))):
        if not n(dx,dy):return p
def fit(n):
    a,R,S,v,k,H,Wd=rock(n);gr=GR[n];Rr=G['r'];al=Rr[...,3]>127;grey=al&(Rr[...,1]>40);cells={}
    m=v.reshape(H,16,Wd,16).transpose(0,2,1,3)[:,:,3:13,3:13].mean((2,3));g=m>-.02;known=k.reshape(H,16,Wd,16).transpose(0,2,1,3).mean((2,3))>.25
    for x,y in gr:
        if x<Wd and y<H:known[y,x]=False;g[y,x]=False
    rr=R.reshape(H,16,Wd,16).transpose(0,2,1,3);ss=S.reshape(H,16,Wd,16).transpose(0,2,1,3)
    def ok(x,y):return g[min(max(y,0),H-1),min(max(x,0),Wd-1)]
    def cost(x,y):
        if not(0<=x<Wd and 0<=y<H):return 0
        if not g[y,x]:return int(rr[y,x].sum()) if known[y,x] else 0
        p=pick(lambda dx,dy:ok(x+dx,y+dy))
        if not known[y,x]:return 0 if p is None else 1
        if p is None:return int(ss[y,x].sum())
        A=np.s_[p[1]:p[1]+16,p[0]:p[0]+16];return int((ss[y,x]&grey[A]).sum()+(rr[y,x]&~al[A]).sum())+1
    for it in range(8):
        ch=0
        for y in range(H):
            for x in range(Wd):
                N=[(x+i,y+j) for i in(-1,0,1) for j in(-1,0,1)];c=sum(cost(*q) for q in N);g[y,x]^=True
                if sum(cost(*q) for q in N)<c-2:ch+=1
                else:g[y,x]^=True
        for y in range(H-1):                    # pairs, for thin arms
            for x in range(Wd-1):
                for q in((x+1,y),(x,y+1)):
                    N={(u+i,w+j) for u,w in((x,y),q) for i in(-1,0,1) for j in(-1,0,1)};c=sum(cost(*t) for t in N);g[y,x]^=True;g[q[1],q[0]]^=True
                    if sum(cost(*t) for t in N)<c-2:ch+=1
                    else:g[y,x]^=True;g[q[1],q[0]]^=True
        if not ch:break
    e=sorted(((cost(x,y),x,y) for y in range(H) for x in range(Wd) if known[y,x]),reverse=True)
    # swirls and dots
    L=np.log(a.sum(2)+20);dec=[];used=np.zeros((H,Wd),bool);cand=[]
    for nm in('sw2','sw3','sw1','dots'):
        for f in range(8 if nm!='dots' else 1):
            p=np.rot90(G[nm],f%4);p=p[:,::-1] if f>3 else p;q=p[...,3]>127;h,w=q.shape
            t=q-q.mean()
            for y in range(0,H*16-h+1,16):
                for x in range(0,Wd*16-w+1,16):
                    b=L[y:y+h,x:x+w]
                    if (a[y:y+h,x:x+w].sum(2)<18).mean()>.3:continue
                    d=b-b.mean();c=(d*t).sum()/np.sqrt((d*d).sum()*(t*t).sum()+1e-6)
                    if c>(.55 if nm!='dots' else .5):cand.append((c+(.12 if nm=='sw2' else .08 if nm=='sw3' else 0),nm,f,x//16,y//16,w//16,h//16))
    for c,nm,f,x,y,w,h in sorted(cand,reverse=True):
        if used[y:y+h,x:x+w].any() or any((i,j) in gr for i in range(x,x+w) for j in range(y,y+h)):continue
        used[y:y+h,x:x+w]=True;dec.append((nm,f,x,y,round(float(c),2)))
    return n,{(x,y) for y in range(H) for x in range(Wd) if g[y,x]},dec,(H,Wd),e[:10],sum(c for c,_,_ in e)
if __name__=='__main__':
    import concurrent.futures as cf
    with cf.ProcessPoolExecutor(3) as ex:O=list(ex.map(fit,'DABCER'))
    pickle.dump({o[0]:o[1:4] for o in O},open('mm/fit.pkl','wb'))
    for n,r,d,(H,Wd),e,t in O:
        print(n,'wrong pixels',t,'worst',e[:7]);print(' '.join(f'{k}{f}@{x},{y}:{c}' for k,f,x,y,c in d))
        for y in range(H):print('%2d '%y+''.join('#' if (x,y) in GR[n] else ':' if (x,y) in r else '.' for x in range(Wd)))
