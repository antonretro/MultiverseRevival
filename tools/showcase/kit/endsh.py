"""ends.py <level> <win file> <from> <to> <step> [png]: where he is after the win, in the real program"""
import sys,re;sys.path.insert(0,'C:/mvr_2/tools/showcase')
from shoot import run;from PIL import Image
lv,w,a,b,s=sys.argv[1:6];k=re.search(r'^keys (.*)',open(w).read(),re.M)[1];T=[str(t) for t in range(int(a),int(b),int(s))]
g,r=run(lv,'C:/mvr_video/shots_e',dict(MVR_SHOT_TICKS=str(int(T[-1])+2),MVR_SHOT_AT=','.join(T),MVR_SHOT_INPUT=k,MVR_SHOT_HUD="1"),'416x240')
for l in (r.stdout+r.stderr).splitlines():
    if 'shot t=' in l:print(l[12:110])
if len(sys.argv)>6:
    P=[Image.open(x).convert('RGB').resize((416,240),0) for x in g][:16];im=Image.new('RGB',(1664,240*((len(P)+3)//4)))
    for i,p in enumerate(P):im.paste(p,(i%4*416,i//4*240))
    im.save(sys.argv[6])
