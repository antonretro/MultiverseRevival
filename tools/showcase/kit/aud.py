"""aud.py <kind> <ticks> <out png> [keys] [styles]: one row per style of the audit levels"""
import sys,re,concurrent.futures as cf;sys.path.insert(0,'C:/mvr_2/tools/showcase')
import shoot;from shoot import run;I='C:/Users/Anthony/Downloads/Multiverse Revival/Data/';shoot.DIRS=[I+d for d in('Demo 2.1','v7.25','v7.8','Classic 2019')]+['C:/mvr_2/data/ours'];from PIL import Image
kind,t,o=sys.argv[1:4];k=sys.argv[4] if len(sys.argv)>4 else '1-2:L';S=(sys.argv[5] if len(sys.argv)>5 else 'SMB,SMB3,SMW,NSMBU,NSMBWii').split(',');T=t.split(',')
def one(s):
    g,r=run(f'C:/mvr_video/audit/{kind}_{s}.map',f'C:/mvr_video/shots_{s}',dict(MVR_SHOT_TICKS=str(int(T[-1])+2),MVR_SHOT_AT=t,MVR_SHOT_INPUT=k),'416x240')
    g.sort(key=lambda p:int(re.findall(r'shot_0*(\d+)',p)[-1]));return [Image.open(x).convert('RGB').resize((416,240),0) for x in g],r.returncode
with cf.ThreadPoolExecutor(2) as ex:R=list(ex.map(one,S))
im=Image.new('RGB',(416*len(T),240*len(S)))
for j,(P,c) in enumerate(R):
    print(S[j],c,len(P))
    for i,p in enumerate(P):im.paste(p,(i*416,j*240))
im.save(o)
