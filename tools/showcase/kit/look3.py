"""look.py <level> <out.png> <stage>:<camx>:<camy> ...: pictures from the real game, any area (0 = main, 1.. = Sub1..), side by side"""
import sys,copy,msgpack;sys.path[:0]=['C:/mvr_2/tools/showcase']
from shoot import run
from PIL import Image
import concurrent.futures as cf
lv,out,Q=sys.argv[1],sys.argv[2],[q.split(':') for q in sys.argv[3:]];h,b=open(lv,'rb').read().split(b'|',1);m=msgpack.unpackb(b,raw=False);S=[m]+(m.get('SubStage') or []);f={}
for s in {int(q[0]) for q in Q}:
    j=dict(S[s]);[j.__setitem__(k,m.get(k)) for k in('Texture','CustomEnemyTemplate','Title','Creator','GameTheme','Version')];j['SubStage']=None if s else m.get('SubStage');f[s]=f'C:/mvr_video/shots/lookm_{s}.sfmb_map';open(f[s],'wb').write(h+b'|'+msgpack.packb(j))
def one(k):
    s,x,y=Q[k];g,r=run(f[int(s)],f'C:/mvr_video/shots/ln{k}',dict(MVR_SHOT_TICKS='60',MVR_SHOT_AT='60',MVR_SHOT_INVINCIBLE='1',MVR_SHOT_CAM_X=x,MVR_SHOT_CAM_Y=y));return g[-1] if g else print((r.stdout+r.stderr)[-400:])
with cf.ThreadPoolExecutor(3) as ex:G=list(ex.map(one,range(len(Q))))
n=2 if len(G)<5 else 3;w=832 if n==2 else 640;hh=w*480//832;o=Image.new('RGB',(n*(w+4),(hh+4)*-(-len(G)//n)))
for k,g in enumerate(G):
    if g:o.paste(Image.open(g).convert('RGB').resize((w,hh),0 if n==2 else 1),(k%n*(w+4),k//n*(hh+4)))
o.save(out);print(o.size)
