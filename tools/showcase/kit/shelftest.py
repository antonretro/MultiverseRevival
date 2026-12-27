"""shelftest.py <style> <theme> <png> <name> ...: shelf creatures in a plain level of another style, in the real program"""
import sys,json,zlib,base64,msgpack,numpy as np;sys.path.insert(0,'C:/mvr_2/tools/showcase')
from shoot import run;from PIL import Image
st,th,out=sys.argv[1:4];W,H=48,16;t=np.zeros((H,W),'<u2');t[13:]=25;m=dict(Version="Neoarc's Mario Map v2.4",GameTheme=st,Theme=th,MaxPage=3,MaxVerticalPage=1,RandomSeed=47,TileData=base64.b64encode(zlib.compress(t.tobytes(),9)).decode(),CustomEnemyTemplate=[],Texture=[],Enemy=[])
for i,n in enumerate(sys.argv[4:]):
    d=json.load(open(f'C:/mvr_video/out/shelf/Resources/EnemyLibrary/{n}.json',encoding='utf-8'))
    for k in('Templates','Texture'):
        L=m['CustomEnemyTemplate' if k=='Templates' else k];L+=[x for x in d[k] if x['ID'] not in[y['ID'] for y in L]]
    m['Enemy'].append(dict(Type=3068,TemplateID=d['Templates'][0]['ID'],X=float((7+i*5)*16),Y=float((12 if 'Vine' not in n else 10)*16)))
p='C:/mvr_video/work/pr/shelftest.sfmb_map';open(p,'wb').write(b"Neoarc's bJson v0.1|"+msgpack.packb(m))
g,r=run(p,'C:/mvr_video/shots_s',dict(MVR_SHOT_TICKS='332',MVR_SHOT_AT='40,150,240,330',MVR_SHOT_INPUT='20-330:R'),'832x480');I=[Image.open(x).convert('RGB') for x in g][-4:]
im=Image.new('RGB',(1672,968))
for i,q in enumerate(I):im.paste(q.resize((832,480),0),(i%2*840,i//2*488))
im.save(out)
