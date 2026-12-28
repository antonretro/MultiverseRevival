"""mmshots.py <out png> <area[:camx[:camy[:ticks]]]> ...: Moonlit Maroon's areas in the real game"""
import sys,os;sys.path[:0]=['C:/mvr_2/tools/showcase'];os.environ['MVR_MORE']='C:/Users/Anthony/Downloads/Multiverse Revival/Data/v7.25'
from shoot import run
from PIL import Image
import concurrent.futures as cf
J=[a.split(':') for a in sys.argv[2:]]
def one(k):
    j=J[k]+['']*3;t=j[3] or '60';e=dict(MVR_SHOT_TICKS=t,MVR_SHOT_AT=t,MVR_SHOT_INVINCIBLE='1')
    if j[1]:e['MVR_SHOT_CAM_X']=j[1]
    if j[2]:e['MVR_SHOT_CAM_Y']=j[2]
    g,r=run(f'C:/mvr_video/work/ec{j[0]}.sfmb_map',f'C:/mvr_video/shots/ec{k}',e);return g[-1] if g else print((r.stdout+r.stderr)[-600:])
with cf.ThreadPoolExecutor(3) as ex:G=list(ex.map(one,range(len(J))))
o=Image.new('RGB',(1664 if len(G)>1 else 832,484*((len(G)+1)//2)))
for k,g in enumerate(G):
    if g:o.paste(Image.open(g).convert('RGB').resize((832,480),0),(k%2*834,k//2*484))
o.save(sys.argv[1])
