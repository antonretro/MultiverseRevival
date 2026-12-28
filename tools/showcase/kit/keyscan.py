"""keyscan.py: every property of every object in the original levels that the game's code never names (per object type, with how often and the values)"""
import json,sys,glob,os,re,collections,concurrent.futures as cf
R='C:/Users/Anthony/Downloads/Multiverse Revival/Data/'
src=''.join(open(f,encoding='utf-8',errors='replace').read() for d in('game','app') for r,_,fs in os.walk('C:/mvr_2/'+d) for f in (os.path.join(r,x) for x in fs) if f.endswith(('.cpp','.h')))
def rd(f):
    try:b=open(f,'rb').read()
    except OSError:return f,None
    for enc in('utf-8-sig','utf-16'):
        try:return f,json.loads(b.decode(enc))
        except Exception:pass
    return f,None
U=collections.defaultdict(lambda:[0,collections.Counter(),set()]);bad=[];n=0
F=[f for f in glob.glob(R+'*/Resources/Map/**/*.map',recursive=True)]
def walk(s,tag):
    for k,v in s.items():
        if isinstance(v,list) and v and isinstance(v[0],dict) and k not in('SubStage',):
            for o in v:
                if not isinstance(o,dict):continue
                for a,b in o.items():
                    if '"'+a+'"' not in src:u=U[(k,o.get('Type'),a)];u[0]+=1;u[1][str(b)[:30]]+=1;u[2].add(tag)
        elif k!='SubStage' and '"'+k+'"' not in src:u=U[('level','',k)];u[0]+=1;u[1][str(v)[:30]]+=1;u[2].add(tag)
    for q in s.get('SubStage') or []:
        if isinstance(q,dict):walk(q,tag)
for f in F:
    _,m=rd(f)
    if not isinstance(m,dict):bad.append(f);continue
    n+=1;walk(m,f[len(R):].replace('\\','/').replace('/Resources/Map',''))
print(n,'levels read,',len(bad),'not plain')
for k,(c,v,t) in sorted(U.items(),key=lambda x:(str(x[0][2]),str(x[0][1]))):print(k,c,dict(v.most_common(4)),len(t),sorted(t)[:2])
