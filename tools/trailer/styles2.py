from clip import *
import concurrent.futures as cf
m=rd('C:/Users/Anthony/Downloads/SFMB-DEMO2.1/Resources/Map/Classic/1-1.sfmb_map')
S=['SMB','SMB2','SMB3','SMW','YoshiIsland','SML2','SML1GB','WL2','SMAS','SMA4','NSMB','NSMBU','NSMBWii','SMO','MarioInKA','CandyArcade','City','SM64','Wonder','SMEW','WarioLand','Stickman','DELTARUNE','NSMBUNext']
S=sys.argv[1].split(',') if len(sys.argv)>1 else S
def go(s):m2=dict(m,GameTheme=s);return run('sj_'+s,m2,'20-75:R;76-400:RB;100-118:RBJ;215-240:RBJ;300-322:RBJ;372-400:RBJ',294,354)
with cf.ThreadPoolExecutor(2) as ex:list(ex.map(go,S))
sheet(['sj_'+s for s in S],'sj.png',cols=4,at=.75)
