"""replay.py <level> <saved game> <out png> tick,tick,...: plays a saved game in the real program and takes pictures"""
import sys,re,os
sys.path[:0]=['C:/mvr_2/tools/showcase'];os.environ.setdefault('MVR_MORE','C:/Users/Anthony/Downloads/Multiverse Revival/Data/v7.25')
from shoot import run
from PIL import Image
lv,sv,o,t=sys.argv[1:5];k=re.search(r'^keys (.*)$',open(sv).read(),re.M)[1]
import glob
for x in glob.glob('C:/mvr_video/shots/rp/shot_*'):os.remove(x)   # no pictures of an earlier replay
g,r=run(os.path.abspath(lv),'C:/mvr_video/shots/rp',dict(MVR_SHOT_INPUT=k,MVR_SHOT_TICKS=t.split(',')[-1],MVR_SHOT_AT=t));print(r.returncode,len(g),(r.stdout+r.stderr)[-200:])
P=[Image.open(x).convert('RGB').resize((832,480),0) for x in g];im=Image.new('RGB',(1664,480*((len(P)+1)//2)))
for i,p in enumerate(P):im.paste(p,(i%2*832,i//2*480))
im.save(o)
