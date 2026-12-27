"""clip.py: frames of real play (416x240, one per tick) for the trailer. run(tag, level dict or file, keys, a, b) -> C:/mvr_video/tr/f/<tag>/ png-less raw .npy"""
import os,subprocess,glob,msgpack,sys,numpy as np
from PIL import Image
G='C:/Users/Anthony/Downloads/Multiverse Revival/Data/';D=['C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz']+[G+n for n in('Wonder','SM64','v7.25','SML1','SML2Color','v7.8')]+['C:/mvr_2/data/ours'];O='C:/mvr_video/tr/'
def rd(f):return msgpack.unpackb(open(f,'rb').read().split(b'|',1)[1],raw=False,strict_map_key=False)
def wr(m,f):open(f,'wb').write(b"Neoarc's bJson v0.1|"+msgpack.packb(m));return f
def run(tag,lv,keys,a,b,env={},step=1,exe='C:/mvr_video/work/mvr_shot.exe'):
    w=O+'f/'+tag;os.makedirs(w,exist_ok=True);[os.remove(g) for g in glob.glob(w+'/*.bmp')]
    if isinstance(lv,dict):lv=wr(lv,O+'f/'+tag+'.sfmb_map')
    e=dict(os.environ,SDL_AUDIODRIVER='dummy',MVR_SHOT_HIDDEN='1',MVR_SHOT_LEVEL=lv,MVR_SHOT_TICKS=str(b),MVR_SHOT_AT=','.join(map(str,range(a,b+1,step))),MVR_SHOT_INPUT=keys,**env);e['PATH']='C:/mingw64/bin;'+e['PATH']
    r=subprocess.run([exe,*D,'--snapshot',w],env=e,cwd=w,capture_output=True,text=True,errors='replace',timeout=55);L=sorted(glob.glob(w+'/shot_*.bmp'),key=lambda f:int(f.split('_')[-1][:-4]))
    if not L:print(tag,'NOTHING',(r.stdout+r.stderr)[-300:]);return
    F=np.stack([np.asarray(Image.open(f).convert('RGB')) for f in L]);np.save(O+tag+'.npy',F);[os.remove(f) for f in L]
    p=[l.split('shot ')[1] for l in (r.stdout+r.stderr).splitlines() if 'shot t=' in l];print(tag,F.shape,p[-1][:60]);return F
def sheet(tags,out,cols=6,z=1,at=.5):
    I=[(t,np.load(O+t+'.npy',mmap_mode='r')) for t in tags if os.path.exists(O+t+'.npy')];h,w=I[0][1].shape[1:3];im=Image.new('RGB',(cols*(w+2),-(-len(I)//cols)*(h+2)))
    for k,(t,F) in enumerate(I):im.paste(Image.fromarray(np.asarray(F[int(len(F)*at)])),(k%cols*(w+2),k//cols*(h+2)))
    im.save(O+out)
def film(tag,lv,keys,a,b,env={}):
    """like run, straight into a video of best quality"""
    w=O+'f/'+tag;os.makedirs(w,exist_ok=True);[os.remove(g) for g in glob.glob(w+'/*.bmp')]
    if isinstance(lv,dict):lv=wr(lv,O+'f/'+tag+'.sfmb_map')
    e=dict(os.environ,SDL_AUDIODRIVER='dummy',MVR_SHOT_HIDDEN='1',MVR_SHOT_LEVEL=lv,MVR_SHOT_TICKS=str(b),MVR_SHOT_AT=','.join(map(str,range(a,b+1))),MVR_SHOT_INPUT=keys,**env);e['PATH']='C:/mingw64/bin;'+e['PATH']
    r=subprocess.run([EXE,*D,'--snapshot',w],env=e,cwd=w,capture_output=True,text=True,errors='replace',timeout=110);n=len(glob.glob(w+'/shot_*.bmp'))
    if not n:print(tag,'NOTHING',(r.stdout+r.stderr)[-300:]);return
    subprocess.run(['ffmpeg','-v','error','-y','-framerate','60','-start_number',str(a),'-i',w+'/shot_%d.bmp','-c:v','libx264','-preset','veryfast','-crf','8','-pix_fmt','yuv444p',O+tag+'.mkv'],check=True);[os.remove(g) for g in glob.glob(w+'/*.bmp')]
    p=[l.split('shot ')[1] for l in (r.stdout+r.stderr).splitlines() if 'shot t=' in l];open(O+tag+'.pos','w').write('\n'.join(p));print(tag,n,p[-1][:50])
def keys(f):return [l[5:].strip() for l in open(f) if l.startswith('keys ')][-1]
EXE='C:/mvr_video/work/mvr_shot.exe'
