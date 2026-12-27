"""wallfilm.py [first] [count]: a second of real play from every different level there is, small, for the opening wall -> wall/<n>.npy + wall/list.json"""
import re,glob,os,sys,subprocess,json,hashlib,datetime,msgpack,concurrent.futures as cf,numpy as np
from PIL import Image
sys.stdout.reconfigure(encoding='utf-8')
P='C:/Users/Anthony/Downloads/Multiverse Revival/';G=P+'Data/';D=['C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz']+[G+n for n in('Wonder','SM64','v7.25','SML1','SML2Color','v7.8','Classic 2019')]+['C:/mvr_2/data/ours']
O='C:/mvr_video/tr/wall/';os.makedirs(O,exist_ok=True);KEY=bytes((19,82,3,15,18,44,66,77));A64='-0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijklmnopqrstuvwxyz'
def load(f):
    b=open(f,'rb').read()
    if b[:40].find(b'Encrypted')>=0:
        s=b.index(b'|')+1;c=np.frombuffer(b[s:-32],np.uint8);b=(c^np.resize(np.frombuffer(KEY,np.uint8),len(c))).tobytes()
    elif b[:30].find(b'bJson')>=0:return msgpack.unpackb(b.split(b'|',1)[1],raw=False,strict_map_key=False)
    b=b[3:] if b[:3]==b'\xef\xbb\xbf' else b
    try:t=b.decode('utf-8')
    except UnicodeDecodeError:t=b.decode('latin-1')
    return json.loads(t,strict=False)
def when(f):
    b=os.path.basename(f)
    if b[0]=='-' and len(b)>20:
        t=0
        for c in b[:8]:t=t*64+A64.index(c)
        return datetime.datetime.fromtimestamp(t/1000).strftime('%Y-%m')
    if '[' in b and b.split('[')[-1][:15].isdigit():return datetime.datetime.fromtimestamp(((int(b.split('[')[-1].split(']')[0])>>22)+1420070400000)/1000).strftime('%Y-%m')
def pool():
    L=[];seen=set()
    for r in(D[0]+'/Resources/Map',G+'v7.8/Resources/Map',G+'Classic 2019/Resources/Map',P+'MyLevels/Downloaded','C:/mvr_video/out/levels'):
        for f in sorted(glob.glob(glob.escape(r)+'/**/*.sfmb_map',recursive=True)+glob.glob(glob.escape(r)+'/**/*.map',recursive=True)):
            try:m=load(f)
            except Exception as e:continue
            k=hashlib.md5(str(m.get('TileData')).encode()).hexdigest()
            if k in seen or not m.get('TileData'):continue
            seen.add(k);L.append(dict(file=f.replace('\\','/'),title=m.get('Title') or '',by=m.get('Creator') or '',style=m.get('GameTheme') or 'SMB',theme=str(m.get('Theme')),when=when(f)))
    return L
PAT=['1-44:RB;45-70:RJB;71-95:RB;96-125:RJB;126-156:RB','1-20:RB;21-50:RJB;53-75:RB;76-104:RJB;107-156:RB','1-60:R;61-90:RJ;93-120:R;121-150:RJ','8-34:RJB;40-66:RJB;72-98:RJB;104-130:RJB;136-156:RJB']
def one(a):
    """best of four ways to start: the one in which the player gets furthest and is still moving at the end"""
    k,j=a;out=O+f'{k}.npy'
    if os.path.exists(out):return 1
    w=f'C:/mvr_video/tr/f/wl{k}';os.makedirs(w,exist_ok=True);AT=range(100,157,4);best=(-1e9,None)
    for q in PAT:
        e=dict(os.environ,SDL_AUDIODRIVER='dummy',MVR_SHOT_HIDDEN='1',MVR_SHOT_LEVEL=j['file'],MVR_SHOT_TICKS='156',MVR_SHOT_AT=','.join(map(str,AT)),MVR_SHOT_INPUT=q,MVR_SHOT_POS='1');e['PATH']='C:/mingw64/bin;'+e['PATH']
        try:r=subprocess.run(['C:/mvr_video/work/mvr_new3.exe',*D,'--snapshot',w],env=e,cwd=w,capture_output=True,text=True,errors='replace',timeout=40)
        except Exception:break
        P=[(float(x),float(y),float(cy)) for x,y,cy in re.findall(r'shot t=1\d\d .*?px=([\d.-]+) py=([\d.-]+) cam=[\d.-]+,([\d.-]+)',r.stdout+r.stderr)];F=sorted(glob.glob(w+'/shot_*.bmp'),key=lambda f:int(f.split('_')[-1][:-4]))
        if len(F)<15 or len(P)<50:break
        P=P[::4]
        mv=sum(abs(P[i+1][0]-P[i][0])>2 for i in range(len(P)-1));ok=mv>=11 and all(-8<y-c<232 for _,y,c in P);sc=mv+(20 if ok else 0)
        if sc>best[0]:best=(sc,np.stack([np.asarray(Image.open(f).convert('RGB').resize((416,240),Image.BOX if j['style'].startswith(('NSMB','Creep','Wonder')) else Image.NEAREST).crop((0,3,416,237))) for f in F]))
        if ok:break
    if best[1] is not None:np.save(out,best[1]);open(O+f'{k}.txt','w').write(str(best[0]))
    for f in glob.glob(w+'/*'):os.remove(f)
    os.rmdir(w);return int(best[1] is not None)
if __name__=='__main__':
    if not os.path.exists(O+'list.json'):json.dump(pool(),open(O+'list.json','w',encoding='utf-8'),ensure_ascii=False,indent=0)
    L=json.load(open(O+'list.json',encoding='utf-8'));a,n=(int(v) for v in(sys.argv[1:3] if len(sys.argv)>2 else (0,9999)));J=list(enumerate(L))[a:a+n]
    if n:
        with cf.ThreadPoolExecutor(3) as ex:print(len(L),'levels; filmed',sum(ex.map(one,J)),'of',len(J))
    else:
        from collections import Counter
        print(len(L),Counter(l['style'] for l in L).most_common(40),Counter((l['when'] or '')[:4] for l in L))
