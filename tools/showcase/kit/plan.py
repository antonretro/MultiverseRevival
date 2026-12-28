"""plan.py <level> <out png> [area]: a level drawn from its own file: pictures, creatures, coins, hidden note blocks (pink), pipes (direction)"""
import sys,msgpack,zlib,base64,numpy as np
from PIL import Image,ImageDraw
j=msgpack.unpackb(open(sys.argv[1],'rb').read().split(b'|',1)[1]);A=int(sys.argv[3]) if len(sys.argv)>3 else 0
T={t['ID']:Image.fromarray(np.frombuffer(zlib.decompress(base64.b64decode(t['Data'])),np.uint8).reshape(t['Height'],t['Width'],4)[::-1].copy()) for t in j['Texture']}
s=([j]+(j['SubStage'] or []))[A];W,H=s['MaxPage']*256,s['MaxVerticalPage']*256;o=Image.new('RGBA',(W,H))
for f in(False,True):
    for e in s['EventObject']:
        if e['Type']==6040 and e['IsFront']==f:p=T[e['PixelArtID']];o.paste(p,(int(e['X']-p.width/2),int(e['Y']-p.height)),p)
k={t['ID']:t for t in j['CustomEnemyTemplate'] or []}
for e in s['Enemy'] or []:
    if 'TemplateID' in e:p=T[k[e['TemplateID']]['PixelArtID'].split(',')[1]];h=k[e['TemplateID']]['HitBoxHeight'];o.paste(p,(int(e['X']-p.width/2),int(e['Y']-h/2-p.height/2)),p)
d=ImageDraw.Draw(o)
for i in s['Item'] or []:x,y=i['Index']%(W//16)*16,i['Index']//(W//16)*16;d.ellipse((x+3,y+1,x+12,y+14),fill=(255,255,0) if i['Type']==2001 else (255,120,255))
t=np.frombuffer(zlib.decompress(base64.b64decode(s['TileData'])),'<u2').reshape(H//16,W//16)
for y,x in np.argwhere(t==4):d.rectangle((x*16,y*16,x*16+15,y*16+4),fill=(255,0,255))
for m in s['MapObject'] or []:d.text((m['X']*16+2,m['Y']*16),str(m['Direction']),fill='white')
if H>3*W:                                                             # a shaft: strips side by side
    n=4;h=-(-H//n);q=Image.new('RGBA',(n*(W+10),h))
    for i in range(n):q.paste(o.crop((0,i*h,W,i*h+h)),(i*(W+10),0))
    o=q
o.convert('RGB').save(sys.argv[2])
