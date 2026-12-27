"""audit78.py <out dir>: small levels that show the fixes of the 7.8 comparison (car, eggs, pipe), one file per style."""
import json,sys,os
out=sys.argv[1];os.makedirs(out,exist_ok=True);W,H=48,16
def level(name,style,theme=1,bricks=(),**objects):
    t=[[0]*W for _ in range(H)]
    for x in range(W):t[13][x]=t[14][x]=t[15][x]=121
    for x,y in bricks:t[y][x]=1
    json.dump({'Title':name,'GameTheme':style,'Theme':0,'ThemeSet':theme,'MaxPage':3,'MaxVerticalPage':1,'Time':400,'Version':"Neoarc's Mario Map v1.4",
        'TileData':''.join(f'{v:02X}' for r in t for v in r),**objects},open(f'{out}/{name}.map','w'))
wall=[(22,y) for y in range(4,13)]
for s in('SMB','SMB3','SMW','NSMBU','NSMBWii'):
    level('car_'+s,s,bricks=wall,Vehicle=[dict(Type=8003,X=100.,Y=208.,IsFireClownCar=True),dict(Type=8003,X=300.,Y=208.)],Enemy=[dict(Type=3001,X=250.,Y=208.)])
    level('egg_'+s,s,Vehicle=[dict(Type=8001,X=150.,Y=208.),dict(Type=8005,X=190.,Y=208.),dict(Type=8006,X=230.,Y=208.),dict(Type=8007,X=270.,Y=208.),dict(Type=8001,X=310.,Y=208.,IsBaby=True),dict(Type=8001,X=350.,Y=208.,Hatched=True)])
    level('pipe_'+s,s,MapObject=[dict(Type=1009,X=12,Y=11,Length=4,LeftToRight=False),dict(Type=1009,X=16,Y=11,Length=4,LeftToRight=True)])
