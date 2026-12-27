"""route.py <level file> <out.via> <plan>: way points for the finish search, from the hop map of reach.py.
plan: what to do, in order, e.g. "coins:0 door:0,22,68 go:1,115,4 keys:2 door:2,19,76 go:3,8,12 ...": coins / keys = every key coin / key of
that area (nearest first), go = a place, press = the On/Off button"""
import sys,collections
from reach import areas,Grid
f,out,plan=sys.argv[1:4];LEAF=int(sys.argv[4]) if len(sys.argv)>4 else 1;A=areas(f);names=list(A);G={(k,on):Grid(*A[n],on=on,leaf=LEAF) for k,n in enumerate(names) for on in(0,1)};H={}
def hops(k,on,c):
    q=(k,on,c)
    if q not in H:
        H[q]=[(on,h) for h in G[k,on].hops(*c)]
        for o in A[names[k]][0].get('EventObject') or []:
            if o['Type']==6062 and abs(o['X']/16-.5-c[0])<=1.2 and abs(o['Y']/16-1-c[1])<=1:H[q].append((1-on,c))
    return H[q]
def path(k,s,ok):
    P={s:None};Q=collections.deque([s])
    while Q:
        s=Q.popleft()
        if ok(s[1]):
            r=[]
            while s:r.append(s);s=P[s]
            return r[::-1]
        for n in hops(k,*s):
            if n not in P:P[n]=s;Q.append(n)
def items(k,t):W=A[names[k]][1].shape[1];return [(o['Index']%W,o['Index']//W) for o in A[names[k]][0]['Item'] if o['Type']==t]
near=lambda c,r=1,up=4:(lambda q:abs(q[0]-c[0])<=r and -up<=c[1]-q[1]<=1)
V=[];d=A[''][0]['Design']['PlayBot'];st=(0,G[0,0].near(d['X']/16,d['Y']/16));k0=0
def add(k,p,need=0):
    for on,c in p[1:]:V.append(f'{k}:{c[0]+.5},{c[1]+1}'+(f',{need}' if need else ''))
for step in plan.split():
    a,b=step.split(':');b=[int(v) for v in b.split(',')];k=b[0]
    if k!=k0:k0=k;st=(0,None)
    if len(b)>3:st=(st[0],G[k,0].near(b[3],b[4]))
    if a in('coins','keys'):
        L=items(k,2024 if a=='coins' else 2025);n=0
        while L:
            R=[(len(p),c,p) for c in L if (p:=path(k,st,near(c,2 if a=='keys' else 1,5 if a=='keys' else 4)))]
            if not R:print('no way to',L,'from',k,st);break
            _,c,p=min(R);add(k,p);n+=1;V.append(f'{k}:{c[0]+.5},{c[1]+1}'+(f',{n}' if a=='coins' else ''));st=p[-1];L.remove(c)
    else:
        p=path(k,st,near((b[1],b[2]),1,1))
        if not p:print('no way to',step,'from',st);break
        add(k,p);st=p[-1]
    print(step,'->',st,len(V))
W=[v for i,v in enumerate(V) if i==0 or v!=V[i-1]];open(out,'w').write(';'.join(W));print(len(W),'points')
