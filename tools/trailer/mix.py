import json,subprocess,sys,concurrent.futures as cf
L=json.load(open('C:/mvr_video/tr/wall/list.json',encoding='utf-8'))
def f(k):
    if isinstance(k,int):return L[k]['file']
    r=[l['file'] for l in L if k in l['file']];assert len(r)==1,(k,r);return r[0]
T=dict(m3d=373,indigo=380,choco=386,water=390,edge=388,autk=400,volc='v7.8/Resources/Map/NSMBWiiSuperWorld/8-9.map',smb4='v7.8/Resources/Map/SMB4/1-A.map',mush='v7.8/Resources/Map/SuperMarioBrosMultiDemo/1-3.map',tower='CrumblingTowerOfPeril',sea='Yonder/2-3',pebble='Pebble Path',desert='Desert Expedition',glow='Glow Mountain',sunset='Sunset Duty',chomp='Chompfall',forest='Forest of the Wild',crab='Crab Island')
if __name__=='__main__':
    J=sys.argv[2:] or list(T)
    def go(t):
        try:p=f(T[t])
        except AssertionError as e:return print(t,'?',e)
        r=subprocess.run([sys.executable,'C:/mvr_video/tr/rec2.py','m_'+t,p,sys.argv[1]],capture_output=True,text=True);print((r.stdout+r.stderr)[-260:],flush=True)
    with cf.ThreadPoolExecutor(2) as ex:list(ex.map(go,J))
