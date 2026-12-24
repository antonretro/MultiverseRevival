import json
from pathlib import Path
from PIL import Image, ImageDraw
O=Path('E:/mvr_wonder_export/overlay/Resources/GameThemes/Wonder'); fs=sorted(f for f in (O/'EnemyLibrary').glob('*.json') if f.stem!='index'); print(len(fs))
S=Image.new('RGB',(10*150,((len(fs)+9)//10)*165),(110,160,220)); D=ImageDraw.Draw(S); tot=0
for i,f in enumerate(fs):
    e=json.loads(f.read_text(encoding='utf8')); tot+=f.stat().st_size; P={t['ID']:t for t in e['Texture']}
    x,y=i%10*150,i//10*165; D.text((x+3,y+2),f.stem[:24],fill='white')
    for k,t in enumerate(e['Templates'][:2]):
        l=t.get('PixelArtID-Walk') or t.get('PixelArtID'); ids=l.split(','); sh,a,b,w,h=P[ids[len(ids)//3]]['MVR_HD'].split(); a,b,w,h=map(int,(a,b,w,h))
        n=min(len(e['Templates']),2); im=Image.open(O/'Sprite'/f'{sh}.png').crop((a,b,a+w,b+h)); W=146//n; im.thumbnail((W,140)); S.paste(im,(x+k*W+(W-im.width)//2,y+160-im.height),im)
S.save('E:/mvr_tmp/w3dt/lib.png'); print(tot//1024,'KB json')
