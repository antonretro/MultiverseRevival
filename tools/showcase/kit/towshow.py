import pickle,numpy as np
Y='C:/mvr_video/yt/l3/';S,off,p=pickle.load(open(Y+'tow.pkl','rb'));sz=dict(b6c=6,b4=4,b2=2,log=1)
D=pickle.load(open(Y+'towraw.pkl','rb'));Q={}
for i in off:
    for k,x,y,s in D[i]:
        if k in sz:
            z=(k,x//16,round((y+off[i]-p)/16));Q.setdefault(z,[]).append(s)
B=[(len(v),np.mean(v),z) for z,v in Q.items() if len(v)>4];rows=[z[2] for n,m,z in B];r0=min(rows);H=max(rows)-r0+7;g=[[' ']*26 for _ in range(H)];L=[]
for K in('b6c','b4','b2','log'):
    for n,m,(k,x,y) in sorted([b for b in B if b[2][0]==K],key=lambda b:-b[0]*b[1]):
        c=[(x+a,y-r0+b) for a in range(sz[k]) for b in range(sz[k])];c=[(a,b) for a,b in c if 0<=a<26 and b<H]
        if sum(g[b][a]!=' ' for a,b in c)>len(c)*.13:continue
        for a,b in c:g[b][a]={'b6c':'6','b4':'4','b2':'2','log':'='}[k]
        L.append((k,x,y-r0,n,round(float(m),2)))
print('r0',r0)
for j,r in enumerate(g):print(f'{j:3d}',''.join(r))
print(sorted(L,key=lambda l:(l[2],l[1])))
pickle.dump((r0,p,L),open(Y+'towgrid.pkl','wb'))
