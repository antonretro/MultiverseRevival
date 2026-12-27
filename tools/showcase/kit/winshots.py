"""winshots.py <level> <win file> <out png> <tick,tick,...>: pictures of the finishing game, played in the real program."""
import sys,re;sys.path.insert(0,'C:/mvr_2/tools/showcase')
from shoot import run;from PIL import Image
lv,w,o,t=sys.argv[1:5];k=re.search(r'^keys (.*)',open(w).read(),re.M)[1]
T=t.split(',');g,r=run(lv,'C:/mvr_video/shots',dict(MVR_SHOT_TICKS=str(int(T[-1])+2),MVR_SHOT_AT=t,MVR_SHOT_INPUT=k))
print(r.returncode,len(g),(r.stdout+r.stderr)[-300:]);g.sort(key=lambda p:int(re.findall(r'shot_0*(\d+)',p)[-1]))
P=[Image.open(x).convert('RGB').resize((832,480),0) for x in g];im=Image.new('RGB',(1664,480*((len(P)+1)//2)))
for i,p in enumerate(P):im.paste(p,(i%2*832,i//2*480));p.save(f'C:/mvr_video/work/win_{i}.png')
im.save(o)
