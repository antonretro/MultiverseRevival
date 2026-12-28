"""play the level hidden and take pictures: shoot.py <level> <out png> tick,tick,... [--keys file]"""
import os,subprocess,glob,sys,concurrent.futures as cf
from PIL import Image
os.environ['PATH']=r'C:\mingw64\bin;'+os.environ['PATH']
DIRS=['C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz',*[d for d in os.environ.get('MVR_MORE','').split(';') if d],'C:/mvr_2/data/ours']   # MVR_MORE: more data folders, for example the one with the Odyssey style
def run(level,out,env,size='832x480'):
    os.makedirs(out,exist_ok=True)
    for g in glob.glob(out+'/*.bmp'):os.remove(g)
    e=dict(os.environ,SDL_AUDIODRIVER='dummy',MVR_SHOT_HIDDEN='1',MVR_SHOT_LEVEL=level,MVR_SHOT_WINDOW=size,**env)
    r=subprocess.run([os.environ.get('MVR_EXE','C:/mvr_sweep/build2/MultiverseRevival.exe'),*DIRS,'--snapshot',out],env=e,cwd=out,capture_output=True,text=True,errors='replace',timeout=55);return sorted(glob.glob(out+'/shot_*.bmp')),r
if __name__=='__main__':
    lv,o,t=sys.argv[1:4];g,r=run(lv,'C:/mvr_video/shots',dict(MVR_SHOT_TICKS=t.split(',')[-1],MVR_SHOT_AT=t,MVR_SHOT_INVINCIBLE='1'));print(r.returncode,len(g),(r.stdout+r.stderr)[-700:])
    if g:
        P=[Image.open(x).convert('RGB').resize((832,480),0) for x in g];im=Image.new('RGB',(1664,480*((len(P)+1)//2)))
        for k,p in enumerate(P):im.paste(p,(k%2*832,k//2*480))
        im.save(o)
