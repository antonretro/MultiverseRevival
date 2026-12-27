"""mix2.py: runs the picked levels with a few simple ways of playing; one picture every 45 ticks, to choose the moments from"""
import os,sys,glob,subprocess,concurrent.futures as cf
from PIL import Image,ImageDraw
sys.path.insert(0,'C:/mvr_video/tr');from mix import T,f
import wallfilm as wf
O='C:/mvr_video/tr/'
def pat(k,n=1700):
    """0: long jumps, 1: short hops, 2: runs, waits a little, jumps"""
    s=[];t=1;c=[(34,'RB'),(26,'RJB'),(16,'RB'),(12,'RJB')] if k==0 else [(18,'RB'),(14,'RJB')] if k==1 else [(50,'RB'),(30,'RJB'),(20,''),(24,'RB'),(30,'RJB'),(12,'L')]
    while t<n:
        for d,b in c:
            if b:s.append(f'{t}-{t+d-1}:{b}')
            t+=d
    return ';'.join(s)
def go(a):
    t,k=a;w=O+f'f/x_{t}{k}';os.makedirs(w,exist_ok=True);[os.remove(g) for g in glob.glob(w+'/*')];AT=list(range(60,1650,45))
    e=dict(os.environ,SDL_AUDIODRIVER='dummy',MVR_SHOT_HIDDEN='1',MVR_SHOT_LEVEL=f(T[t]),MVR_SHOT_TICKS='1650',MVR_SHOT_AT=','.join(map(str,AT)),MVR_SHOT_INVINCIBLE='1',MVR_SHOT_INPUT=pat(k),MVR_B3_BUDGET_MS='0');e['PATH']='C:/mingw64/bin;'+e['PATH']
    try:subprocess.run(['C:/mvr_video/work/mvr_new2.exe',*wf.D,'--snapshot',w],env=e,cwd=w,capture_output=True,timeout=90)
    except Exception as x:print(t,k,x)
    F=sorted(glob.glob(w+'/shot_*.bmp'),key=lambda g:int(g.split('_')[-1][:-4]));im=Image.new('RGB',(6*320,-(-len(F)//6)*185 or 1))
    for i,g in enumerate(F):J=Image.open(g).convert('RGB').resize((318,183));ImageDraw.Draw(J).text((3,3),f'{t} {k} t{g.split("_")[-1][:-4]}',fill='yellow',stroke_width=2,stroke_fill='black');im.paste(J,(i%6*320,i//6*185));
    im.save(O+f'x_{t}{k}.png');print(t,k,len(F),flush=True)
if __name__=='__main__':
    with cf.ThreadPoolExecutor(3) as ex:list(ex.map(go,[(t,k) for t in(sys.argv[1:] or T) for k in(0,2)]))
