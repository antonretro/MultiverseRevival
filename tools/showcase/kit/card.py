"""card.py <out png> "<level>|<win file>|t1,t2,t3,t4" ...: a phone picture, one row per level, from the real program (4 game pixels = crisp)"""
import sys,re;sys.path.insert(0,'C:/mvr_2/tools/showcase')
from shoot import run;from PIL import Image
import concurrent.futures as cf
def one(k):
    lv,w,T=sys.argv[2+k].split('|');q=re.findall(r'^keys (\d+-.*)$',open(w).read(),re.M)[-1];t=T.split(',')
    g,r=run(lv,f'C:/mvr_video/shots_c{k}',dict(MVR_SHOT_TICKS=str(int(t[-1])+2),MVR_SHOT_AT=T,MVR_SHOT_INPUT=q),'832x480');return [Image.open(x).convert('RGB') for x in g][-len(t):]
N=len(sys.argv)-2
with cf.ThreadPoolExecutor(2) as ex:R=list(ex.map(one,range(N)))
im=Image.new('RGB',(1672,488*sum((len(r)+1)//2 for r in R)-8),(20,20,24));y=0
for r in R:
    for i,p in enumerate(r):im.paste(p.resize((832,480),0),(i%2*840,y+i//2*488))
    y+=(len(r)+1)//2*488
im.save(sys.argv[1]);print(im.size,[len(r) for r in R])
