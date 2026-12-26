"""shots.py <level> <camx,camx,...> [ticks] [camy] : the real game at several places, side by side"""
import sys;sys.path[:0]=['C:/mvr_2/tools/showcase']
from shoot import run
from PIL import Image
import concurrent.futures as cf
lv,X=sys.argv[1],[int(v) for v in sys.argv[2].split(',')];t=sys.argv[3] if len(sys.argv)>3 else '90';cy=sys.argv[4] if len(sys.argv)>4 else None
def one(k):
    e=dict(MVR_SHOT_TICKS=t,MVR_SHOT_AT=t,MVR_SHOT_INVINCIBLE='1',MVR_SHOT_CAM_X=str(X[k]))
    if cy:e['MVR_SHOT_CAM_Y']=cy
    g,r=run(lv,f'C:/mvr_video/shots/k{k}',e);return g[-1] if g else print((r.stdout+r.stderr)[-500:])
with cf.ThreadPoolExecutor(3) as ex:G=list(ex.map(one,range(len(X))))
o=Image.new('RGB',(1664,484*((len(G)+1)//2)))
for k,g in enumerate(G):
    if g:o.paste(Image.open(g).convert('RGB').resize((832,480),0),(k%2*834,k//2*484))
o.save('C:/mvr_video/work/m.png')
