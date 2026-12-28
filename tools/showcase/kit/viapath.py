"""viapath.py <level> <tag> <area name or -> <x,y> <x,y>[ <x,y>...]: way points for the finish search: the fewest ordinary jumps from place to place (reach.py's
rules; places in tiles, feet = the tile Mario stands in). Points on things that move are left out. Writes kit/<tag>.via"""
import sys,collections
from reach import areas,Grid
def path(g,a,b):
    a,b=g.near(*a),g.near(*b);P={a:None};Q=collections.deque([a])
    while Q:
        q=Q.popleft()
        if q==b:break
        for h in sorted(g.hops(*q),key=lambda h:abs(h[0]-q[0])+abs(h[1]-q[1])):
            if h not in P:P[h]=q;Q.append(h)
    if b not in P:sys.exit(f'no way from {a} to {b}')
    o=[]
    while b:o.append(b);b=P[b]
    return o[::-1]
if __name__=='__main__':
    lev,tag,n=sys.argv[1:4];A=areas(lev);n='' if n=='-' else n;j,t=A[n];g=Grid(j,t);k=list(A).index(n);W=[tuple(map(float,q.split(','))) for q in sys.argv[4:]];o=[]
    for a,b in zip(W,W[1:]):
        for x,y in path(g,a,b)[1:]:
            if (x,y) in g.lift and not(g.solid[y+1,x] or g.semi[y+1,x]):continue
            if not o or o[-1]!=(x,y):o.append((x,y))
    open(f'C:/mvr_video/work/kit/{tag}.via','w').write(''.join(f'{k}:{x+.5},{y+1}\n' for x,y in o));print(tag,len(o),' '.join(f'{x},{y+1}' for x,y in o))
