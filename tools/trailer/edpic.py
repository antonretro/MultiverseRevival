"""pictures of the real editor while a level fills up"""
from clip import *
import time,zlib,base64,concurrent.futures as cf
src=sys.argv[1];N=int(sys.argv[2]);name=sys.argv[3];only=[int(v) for v in sys.argv[4].split(',')] if len(sys.argv)>4 else range(N+1)
m=rd(src);W=m['MaxPage']*16;t0=np.frombuffer(zlib.decompress(base64.b64decode(m['TileData'])),'<u2')
def go(k):
    d=dict(m);r=np.random.default_rng(3);t=t0.copy();x=np.arange(len(t))%W;y=np.arange(len(t))//W;f=k/N
    order=(x/36)*.8+(1-y/ (len(t)//W))*.0+r.random(len(t))*.12;t[order>f*.95]=0;d['TileData']=base64.b64encode(zlib.compress(t.tobytes(),9)).decode()
    for key,at in(('EventObject',.45),('Item',.55),('MapObject',.5),('Enemy',.7)):
        L=m.get(key) or [];n=int(len(L)*min(1,max(0,(f-at)/(.95-at))));L2=sorted(L,key=lambda o:o.get('X',0) if key!='Item' else o['Index']%W);d[key]=L2[:n] or None
    lv=wr(d,O+f'f/ed{name}{k}.sfmb_map');w=O+f'w_ed{name}{k}';os.makedirs(w,exist_ok=True);pic=w+'/p.txt.s.bmp';open(w+'/p.txt','w').write('wait 420\nshot s\nwait 10\n')
    if os.path.exists(pic):os.remove(pic)
    e=dict(os.environ,SDL_AUDIODRIVER='dummy',MVR_CLEAN='1');e['PATH']='C:/mingw64/bin;'+e['PATH'];si=subprocess.STARTUPINFO();si.dwFlags|=1;si.wShowWindow=0
    p=subprocess.Popen(['C:/mvr_video/work/mvr_new.exe',*D,'--hidden','--size','1920x1080','--editor-level',lv,'--pad-script',w+'/p.txt'],cwd=w,env=e,startupinfo=si,stdout=open(w+'/log.txt','w'),stderr=subprocess.STDOUT)
    t=time.time()
    while time.time()-t<45 and not os.path.exists(pic):time.sleep(.3)
    time.sleep(1);p.kill();return os.path.exists(pic)
with cf.ThreadPoolExecutor(2) as ex:print(list(ex.map(go,only)))
