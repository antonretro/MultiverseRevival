# showlib.py: showcase levels with every Wonder enemy, a few to a screen: E:/mvr_tmp/w3dt/lib<k>.map
import json,os,zlib,base64,struct
from pathlib import Path
m0=json.load(open('E:/mvr_tmp/w3dt/show.map',encoding='utf-8-sig')); raw=zlib.decompress(base64.b64decode(m0["TileData"])); H=16; W=len(raw)//2//H
t=struct.unpack(f'<{W*H}H',raw); G=[y for y in range(H) if t[y*W+60]==121][0]
g=[121 if y>=G else 0 for y in range(H) for x in range(W)]
D=Path('E:/mvr_wonder_export/overlay/Resources/GameThemes/Wonder/EnemyLibrary'); fs=sorted(f for f in D.glob('*.json') if f.stem!='index'); k=0; i=0
while i<len(fs):
    m=json.loads(json.dumps(m0)); m['TileData']=base64.b64encode(zlib.compress(struct.pack(f'<{W*H}H',*g))).decode()
    m['Enemy']=[]; m['CustomEnemyTemplate']=[]; m['Texture']=[]; x=6.0; names=[]
    while i<len(fs) and x<24:
        e=json.loads(fs[i].read_text(encoding='utf8')); w=e['Templates'][0]['HitBoxWidth']/16; w=max(w,1.2)
        if x+w>25 and names: break
        fly=e['Templates'][0].get('Behavior')==3
        m['Enemy'].append({'Type':3068,'X':16*(x+w/2),'Y':16.0*(G-(4 if fly else 0)),'TemplateID':e['Templates'][0]['ID']})
        m['CustomEnemyTemplate']+=e['Templates']; m['Texture']+=e['Texture']; names.append(fs[i].stem); x+=w+1.0; i+=1
    m['Title']=f'Wonder enemies {k+1}'; m['UniqueId']=f'wonder-enemies-{k}'; json.dump(m,open(f'E:/mvr_tmp/w3dt/lib{k}.map','w')); print(k,', '.join(names)); k+=1
