"""still.py <level> <area> <camx> <ticks,...> <out>: one place over time (nobody plays)"""
import sys,msgpack;sys.path[:0]=['C:/mvr_2/tools/showcase']
from shoot import run
from PIL import Image
lv,s,x,T,out=sys.argv[1],int(sys.argv[2]),sys.argv[3],sys.argv[4],sys.argv[5];h,b=open(lv,'rb').read().split(b'|',1);m=msgpack.unpackb(b,raw=False)
if s:m.update({a:c for a,c in m['SubStage'][s-1].items() if a not in('Name','SubStage','Texture','CustomEnemyTemplate')})
f='C:/mvr_video/work/still2.sfmb_map';open(f,'wb').write(h+b'|'+msgpack.packb(m));g,r=run(f,'C:/mvr_video/shots/still2',dict(MVR_SHOT_TICKS=T.split(',')[-1],MVR_SHOT_AT=T,MVR_SHOT_INVINCIBLE='1',MVR_SHOT_CAM_X=x,MVR_SHOT_CAM_Y=sys.argv[6] if len(sys.argv)>6 else '0'))
i=Image.new('RGB',(1890,364*-(-len(g)//3)))
for q,p in enumerate(g):i.paste(Image.open(p).convert('RGB').resize((624,360),1),(q%3*630,q//3*364))
i.save(out);print(len(g))
