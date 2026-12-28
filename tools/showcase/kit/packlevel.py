"""one small test level per theme pack, built only from what the editor offers"""
import sys;sys.path[:0]=['C:/mvr_2/tools/showcase']
from autotile import shape
import numpy as np,base64,zlib,msgpack
W,H=32,16
for th in sys.argv[1:] or ('Futuristic','FuturisticDark','Honeycomb','HoneycombNight','Prehistoric','PrehistoricHill','PrehistoricSky','PrehistoricRiver'):
    t=[0]*(W*H)
    def r(x0,y0,x1,y1,v=121):
        for y in range(y0,y1+1):
            for x in range(x0,x1+1):t[y*W+x]=v
    r(0,13,9,15);r(6,11,9,12);r(13,12,31,15);r(20,9,24,11);r(22,7,22,8);r(11,5,14,7);r(11,10,11,10);r(28,3,31,5);r(1,1,4,3);r(2,2,2,2,0)
    t=shape(t,W,H,47)
    for k in range(4):t[9*W+14+k]=(58,59,59,60)[k];[t.__setitem__(y*W+14+k,(74,75,75,76)[k]) for y in(10,11)]
    for k in range(3):t[6*W+17+k]=(35,36,37)[k];t[8*W+2+k]=(67,68,69)[k]
    for y in range(7,12):t[y*W+18]=54
    for k,v in((6,2),(7,1),(8,2)):t[7*W+k]=v
    j=dict(Version="Neoarc's Mario Map v2.4",GameTheme='SMW',Theme=th,MaxPage=2,MaxVerticalPage=1,RandomSeed=47,TileData=base64.b64encode(zlib.compress(np.array(t,'<u2').tobytes(),9)).decode(),Item=None,Enemy=None,EventObject=None,MapObject=[dict(Type=1003,X=3,Y=12)],Vehicle=None,Helmet=None,SubStage=None,Environment=0,InitialShape=-1,AbilityFlag=0x2b3,CanGoBack=True,Design=dict(Camera=dict(X=0.,Y=0.),PlayBot=dict(X=48.,Y=208.)),Title=th,Creator='test',NextStageName='',Time=500,Texture=None,CustomEnemyTemplate=None)
    open(f'C:/mvr_video/work/pk_{th}.sfmb_map','wb').write(b"Neoarc's bJson v0.1|"+msgpack.packb(j))
