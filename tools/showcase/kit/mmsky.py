"""mmsky.py: Moonlit Maroon's sunset sky, painted in flat colours after the video, only where the real game shows open sky (tower and boss)"""
import sys,os;sys.path[:0]=['C:/mvr_2/tools/showcase','C:/mvr_video/work/kit'];os.environ['MVR_MORE']='C:/Users/Anthony/Downloads/Multiverse Revival/Data/v7.25'
import numpy as np
from PIL import Image
import concurrent.futures as cf
from shoot import run
O='C:/mvr_video/yt/mm/art/'
def opened(n,h):
    """True where the plain sky shows: seen from cameras 120 px apart, so Mario never hides a spot in both"""
    Y=sorted({*range(0,h-240+1,120),h-240})
    def one(y):
        g,r=run(f'C:/mvr_video/work/{n}s.sfmb_map',f'C:/mvr_video/shots/{n}s{y}',dict(MVR_SHOT_TICKS='4',MVR_SHOT_AT='4',MVR_SHOT_INVINCIBLE='1',MVR_SHOT_CAM_X='0',MVR_SHOT_CAM_Y=str(y)));return y,np.asarray(Image.open(g[-1]).convert('RGB').resize((416,240),0)).astype(int)
    with cf.ThreadPoolExecutor(3) as ex:S=list(ex.map(one,Y))
    v,c=np.unique(np.concatenate([s.reshape(-1,3) for _,s in S]),axis=0,return_counts=True);b=v[(c*((v[:,2]>200)&(v[:,2]>v[:,0]+60))).argmax()];print(n,'sky colour',b);m=np.zeros((h,416),bool)
    for y,s in S:m[y:y+240]|=(np.abs(s-b).sum(2)<12)
    return m
def sky(h,stops,clouds,seed):
    """bands of flat colour from top to bottom; clouds: (y, colour, bump size)"""
    r=np.random.default_rng(seed);ys=[s[0] for s in stops];band=(np.arange(h)//12*12+6).clip(0,h-1);p=np.stack([np.interp(band,ys,[s[1][k] for s in stops]) for k in range(3)],1)[:,None].repeat(416,1)
    Y,X=np.mgrid[:h,:416]
    for y,c,b in clouds:
        top=np.full(416,1e9);x=-b
        while x<416+b:
            R=b*r.uniform(.55,1.1);cy=y+r.uniform(-.5,.5)*b;d=R*R-(np.arange(416)-x)**2;top=np.minimum(top,np.where(d>0,cy-np.sqrt(d.clip(0))*.8,1e9));x+=R*r.uniform(.7,1.2)
        top=np.minimum(top,y+b*.4).round();m=Y>=top[None]
        k=(1-((Y-y)/(b*3.2)).clip(0,1))[...,None];q=(k*4).round()/4;p=np.where(m[...,None],p*(1-q)+np.array(c)*q,p)
    return p.round()
if __name__=='__main__':
    k=37*16;t=sky(1280,[(0,(58,50,50)),(200,(62,52,52)),(330,(150,66,58)),(430,(205,74,54)),(560,(243,62,28)),(760,(247,92,66)),(980,(250,140,118)),(1280,(252,180,162))],[(700,(250,120,94),46),(840,(251,158,138),52),(960,(252,186,170),56),(1080,(253,208,196),60),(1190,(254,226,216),64)],7)
    b=sky(256,[(0,(70,58,60)),(110,(100,74,78)),(256,(150,104,102))],[(150,(176,140,130),34),(205,(206,176,162),30)],3)
    for n,p,h in(('mm3',t,1280),('mm4',b,256)):
        m=opened(n,h);a=np.dstack([p,m*255.]).astype(np.uint8);Image.fromarray(a).save(O+n+'_sky.png')
