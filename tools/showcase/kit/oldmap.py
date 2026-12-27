"""oldmap.py <old .map> <x0> <x1> [area]: map.py for the JSON files of v7.8 / 2019 (bytes per tile)."""
import sys,json,zlib,base64
b=open(sys.argv[1],'rb').read()
for e in('utf-8-sig','utf-16'):
    try:m=json.loads(b.decode(e));break
    except Exception:pass
if len(sys.argv)>4 and int(sys.argv[4]):m=m['SubStage'][int(sys.argv[4])-1]
W,H=m['MaxPage']*16,(m.get('MaxVerticalPage')or 1)*16;d=m['TileData'];t=zlib.decompress(base64.b64decode(d)) if d.startswith('eJ') else None
if t is None:t=bytes.fromhex(d)
n=len(t)//(W*H);x0,x1=map(int,sys.argv[2:4]);S='#=ABCDEFGHJKLMNPQRSTUVWXYZ';K={0:'.'}
for y in range(H):
    r=''
    for x in range(x0,min(x1,W)):
        v=t[(y*W+x)*n]
        if v not in K:K[v]=S[len(K)-1]
        r+=K[v]
    print(f'{y:3} '+r)
print(x0,{c:v for v,c in K.items()})
for k in('Enemy','Item','MapObject','EventObject','Vehicle'):
    for o in m.get(k)or[]:
        s=1 if k=='MapObject' else 16;X=o.get('X',0)/s
        if x0<=X<x1:print(k,round(X,1),round(o.get('Y',0)/s,1),{a:c for a,c in o.items() if a not in('X','Y') and c not in(None,False,[])})
