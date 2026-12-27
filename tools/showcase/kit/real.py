"""real.py <png> <level|area|spot|keys> ...: real old levels with the installed game's data. area = 0 the level itself, n = sub area cut out as a level"""
import sys,os,json;sys.path.insert(0,'C:/mvr_2/tools/showcase')
import shoot;from PIL import Image
I='C:/Users/Anthony/Downloads/Multiverse Revival/'
shoot.DIRS[:]=['C:/Users/Anthony/Downloads/SFMB-DEMO2.1',I+'Data/v7.25',I+'Data/v7.8',I+'Data/Classic 2019','C:/mvr_2/data/ours']
R=I+'Data/v7.8/Resources/Map/';o=sys.argv[1];tag=o.split('/')[-1][:-4];P=[]
os.makedirs('C:/mvr_video/work/cut',exist_ok=True)
for a in sys.argv[2:]:
    lv,area,at,keys=(a.split('|')+['']*3)[:4];spot=(a.split('|')+['']*4)[4];p=R+lv+'.map'
    if int(area or 0) or spot:
        b=open(p,'rb').read()
        for e in('utf-8-sig','utf-16'):
            try:m=json.loads(b.decode(e));break
            except Exception:pass
        s=m['SubStage'][int(area)-1] if int(area or 0) else m;s['SubStage']=None;O=s.get('MapObject')or[];S=[x for x in O if x['Type']==1003] or [{'Type':1003}];O=[x for x in O if x['Type']!=1003]+S[:1];s['MapObject']=O
        if spot:S[0].update(X=float(spot.split(',')[0]),Y=float(spot.split(',')[1]))
        p='C:/mvr_video/work/cut/'+('Resources/Map/Classic/' if lv.startswith('Classic') else '')+lv.replace('/','_')+'_'+area+'.map';open(p,'w',encoding='utf-8').write(json.dumps(s))
    env=dict(MVR_SHOT_HUD='1',MVR_SHOT_TICKS=str(max(map(int,at.split(',')))+1),MVR_SHOT_AT=at)
    if keys:env['MVR_SHOT_INPUT']=keys
    g,r=shoot.run(p,'C:/mvr_video/shots_'+tag,env,'416x240')
    L=[l for l in (r.stdout+r.stderr).splitlines() if 'shot t=' in l];print(lv,area,len(g),L[-1][6:100] if L else (r.stdout+r.stderr)[-200:])
    g.sort(key=lambda q:int(q.split('shot_')[-1][:-4]));P+=[Image.open(x).convert('RGB').resize((416,240),0) for x in g]
im=Image.new('RGB',(1248,240*((len(P)+2)//3)))
for i,p in enumerate(P):im.paste(p,(i%3*416,i//3*240))
im.save(o)
