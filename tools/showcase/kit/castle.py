"""castle.py <level> <feet x,y> <t0> <t1> <step> <png>: the castle ending from a spot beside the axe, holding Right"""
import sys;sys.path.insert(0,'C:/mvr_2/tools/showcase')
from shoot import run;from PIL import Image
lv,pos,a,b,s,o=sys.argv[1:7];T=[str(t) for t in range(int(a),int(b),int(s))]
g,r=run(lv,'C:/mvr_video/shots_'+o.split('/')[-1][:-4],dict(MVR_SHOT_TICKS=str(int(T[-1])+2),MVR_SHOT_AT=','.join(T),MVR_SHOT_INPUT='1-60:R',MVR_SHOT_POS=pos,MVR_SHOT_HUD='1'),'416x240')
for l in (r.stdout+r.stderr).splitlines():
    if 'shot t=' in l:print(l[12:110])
P=[Image.open(x).convert('RGB').resize((416,240),0) for x in g][:16];im=Image.new('RGB',(1664,240*((len(P)+3)//4)))
for i,p in enumerate(P):im.paste(p,(i%4*416,i//4*240))
im.save(o)
