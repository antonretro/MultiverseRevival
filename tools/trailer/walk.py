from clip import *
import json,time
f=G+'Wonder/Resources/Map/Wonder Stages/1 - Blossom Hill Hop.map';b=open(f,'rb').read();h=b[:b.index(b'|')+1] if b[:6]==b'Neoarc' else b''
js=not h;m=json.loads(b.decode('utf-8-sig')) if js else msgpack.unpackb(b[len(h):],raw=False,strict_map_key=False)
print(js,m.get('GameTheme'),m.get('Theme'),[(e['Type'],round(e['X'])) for e in m['Enemy']][:8],m['Design'])
m['Enemy']=None;m['MapObject']=[o for o in m['MapObject'] if not(o['Type']==1021 and o['X']==24)];lv=O+'f/walk.map' if js else O+'f/walk.sfmb_map'
open(lv,'wb').write(json.dumps(m).encode() if js else h+msgpack.packb(m))
w=O+'w_walk';os.makedirs(w,exist_ok=True);open(w+'/p.txt','w').write('wait 60\nkey F5\nwait 50\nstick 0.6 0 620\nwait 90\n')
e=dict(os.environ,SDL_AUDIODRIVER='dummy',MVR_CLEAN='2');e['PATH']='C:/mingw64/bin;'+e['PATH'];si=subprocess.STARTUPINFO();si.dwFlags|=1;si.wShowWindow=0
p=subprocess.Popen(['C:/mvr_video/work/mvr_new.exe',*D,'--hidden','--size','1920x1080','--editor-level',lv,'--pad-script',w+'/p.txt','--record',O+'walk2.mp4'],cwd=w,env=e,startupinfo=si,stdout=open(w+'/log.txt','w'),stderr=subprocess.STDOUT)
try:p.wait(280);print('ended',p.returncode)
except Exception:p.kill();print('stopped')
print(open(w+'/p.txt.log').read()[-300:] if os.path.exists(w+'/p.txt.log') else '')
