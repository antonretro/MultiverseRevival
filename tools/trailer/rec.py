"""rec.py <tag> <level or style:NAME[:theme]> [seconds] [extra game args]: the level bot plays it, hidden and silent on the speakers, full HD video with game sound"""
import os,sys,subprocess,time
G='C:/Users/Anthony/Downloads/Multiverse Revival/Data/';D=['C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz']+[G+n for n in('Wonder','SM64','v7.25','SML1','SML2Color','v7.8')]+['C:/mvr_2/data/ours']
O='C:/mvr_video/tr/';os.makedirs(O,exist_ok=True);tag,lv=sys.argv[1:3];sec=int(sys.argv[3]) if len(sys.argv)>3 else 240
e=dict(os.environ,SDL_AUDIODRIVER='dummy');e['PATH']='C:/mingw64/bin;'+e['PATH'];w=O+'w_'+tag;os.makedirs(w,exist_ok=True);out=O+tag+'.mp4'
if os.path.exists(out):os.remove(out)
si=subprocess.STARTUPINFO();si.dwFlags|=1;si.wShowWindow=0;t=time.time()
c=['C:/mvr_video/work/mvr_new.exe',*D,'--hidden','--size','1920x1080','--editor-level',lv,'--bot-watch','--record',out,'--bot-result',O+tag+'.txt',*sys.argv[4:]]
p=subprocess.Popen(c,cwd=w,env=e,startupinfo=si,stdout=open(w+'/log.txt','w'),stderr=subprocess.STDOUT)
try:p.wait(sec)
except subprocess.TimeoutExpired:p.kill();p.wait();print('stopped after',sec)
time.sleep(2);print(tag,p.returncode,round(time.time()-t),'s',{f:os.path.getsize(O+f)//1000 for f in os.listdir(O) if f.startswith(tag+'.')},open(O+tag+'.txt').read()[:300] if os.path.exists(O+tag+'.txt') else '')
