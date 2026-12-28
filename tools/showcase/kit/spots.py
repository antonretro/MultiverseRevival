"""spots.py <out png> <tick> <level> x,y [x,y ...] [<level> x,y ...]: in-game pictures from any spot (tiles; y = where the feet are), three at a time"""
import sys,os,msgpack,concurrent.futures as cf
sys.path[:0]=['C:/mvr_2/tools/showcase'];os.environ.setdefault('MVR_MORE','C:/Users/Anthony/Downloads/Multiverse Revival/Data/v7.25')
from shoot import run
from PIL import Image,ImageDraw
o,t=sys.argv[1:3];J=[];lv=None
for a in sys.argv[3:]:
    if a.endswith('.sfmb_map'):lv=a;continue
    J.append((lv,*map(float,a.split(','))))
def one(k):
    lv,x,y=J[k];b=open(lv,'rb').read();i=b.index(b'|')+1;m=msgpack.unpackb(b[i:],strict_map_key=False);H=m['MaxVerticalPage']*16
    m['Design']['PlayBot']=dict(X=x*16,Y=(y+1)*16);m['Design']['Camera']=dict(X=max(0.,x*16-208),Y=float(max(0,min((H-15)*16,(y-7)*16))));m['MapObject']=[e for e in m['MapObject'] or [] if e['Type']!=1003]+[dict(Type=1003,X=int(x),Y=int(y))]
    d=f'C:/mvr_video/shots/sp/{os.path.basename(o)[:-4]}{k}';os.makedirs(d,exist_ok=True);f=d+'/l.sfmb_map';open(f,'wb').write(b[:i]+msgpack.packb(m));g,r=run(f,d,dict(MVR_SHOT_TICKS=t,MVR_SHOT_AT=t,MVR_SHOT_INVINCIBLE='1'));return k,g,(r.stdout+r.stderr)[-300:]
with cf.ThreadPoolExecutor(2) as ex:R=sorted(ex.map(one,range(len(J))))
im=Image.new('RGB',(1664,480*((len(J)+1)//2)));d=ImageDraw.Draw(im)
for k,g,e in R:
    if not g:print(J[k],e);continue
    im.paste(Image.open(g[-1]).convert('RGB').resize((832,480),0),(k%2*832,k//2*480));d.text((k%2*832+4,k//2*480+466),str(J[k][1:]),fill=(0,255,0))
im.save(o)
