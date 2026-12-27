"""map.py <level> <area 0..> <x0> <x1> [y0 y1]: the tiles as text (each kind its own letter), then what stands there"""
import sys,zlib,base64,msgpack,numpy as np
f,n,x0,x1=sys.argv[1],*map(int,sys.argv[2:5]);b=open(f,'rb').read();m=msgpack.unpackb(b.split(b'|',1)[1],raw=False,strict_map_key=False)
if n:m=m['SubStage'][n-1]
W,H=m['MaxPage']*16,(m.get('MaxVerticalPage') or 1)*16;t=np.frombuffer(zlib.decompress(base64.b64decode(m['TileData'])),'<u2').reshape(H,W)
y0,y1=map(int,sys.argv[5:7]) if len(sys.argv)>6 else (0,H);S='#=ABCDEFGHJKLMNPQRSTUVWXYZabcdefgh';K={0:'.'}
for y in range(y0,y1):
    r=''
    for v in t[y,x0:x1]:
        if v not in K:K[v]=S[len(K)-1]
        r+=K[v]
    print(f'{y:3} '+r)
print('x from',x0,{c:int(v) for v,c in K.items()})
for k in('Enemy','Item','MapObject','EventObject'):
    for o in m.get(k) or []:
        s=1 if k=='MapObject' else 16;X,Y=o.get('X',0)/s,o.get('Y',0)/s
        if x0<=X<x1 and y0<=Y<y1:print(k,round(X,1),round(Y,1),{a:c for a,c in o.items() if a not in('X','Y') and c not in(None,False,0,[])})
