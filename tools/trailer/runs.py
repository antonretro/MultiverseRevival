"""runs.py [tags]: random short games per level; keeps the one that gets furthest without losing a life -> runs.json"""
import os,sys,re,json,random,subprocess,time,concurrent.futures as cf
sys.path.insert(0,'C:/mvr_video/tr');from mix import T,f
import wallfilm as wf
O='C:/mvr_video/tr/';N=int(os.environ.get('N','560'));AT=list(range(20,N+1,20))
def pat(r,base=None):
    s=[] if not base else [x for x in base];t=1
    if s:
        k=r.randint(max(1,len(s)//3),len(s));s=s[:k];t=sum(d for d,_ in s)+1
    while t<N:
        d,b=r.choice([(r.randint(8,45),'RB'),(r.randint(5,14),'RJB'),(r.randint(15,34),'RJB'),(r.randint(15,34),'RJB'),(r.randint(4,20),'R')]+([(r.randint(6,20),'')] if r.random()<.3 else []));s.append((d,b));t+=d
        if 'J' in b:s.append((2,'RB'));t+=2
    return s
def txt(s):
    t=1;o=[]
    for d,b in s:
        if b:o.append(f'{t}-{t+d-1}:{b}')
        t+=d
    return ';'.join(o)
def play(tag,k,s,char='0'):
    w=O+f'f/r_{tag}{k}';os.makedirs(w,exist_ok=True)
    e=dict(os.environ,SDL_AUDIODRIVER='dummy',MVR_SHOT_HIDDEN='1',MVR_SHOT_LEVEL=f(T[tag]) if tag in T else tag,MVR_SHOT_TICKS=str(N),MVR_SHOT_AT=','.join(map(str,AT)),MVR_SHOT_INPUT=txt(s));e['PATH']='C:/mingw64/bin;'+e['PATH']
    try:r=subprocess.run(['C:/mvr_video/work/mvr_new2.exe',*wf.D,'--snapshot',w],env=e,cwd=w,capture_output=True,text=True,errors='replace',timeout=40)
    except Exception:return 0,0
    for g in os.listdir(w):
        if g.endswith('.bmp'):os.remove(w+'/'+g)
    P=[(int(a),float(x),float(y),float(c)) for a,x,y,c in re.findall(r'shot t=(\d+).*?px=([\d.-]+) py=([\d.-]+) cam=[\d.-]+,([\d.-]+)',r.stdout+r.stderr)];alive=0;far=0
    for a,x,y,c in P:
        if y-c>236 or (alive and x<far-250):break
        alive=a;far=max(far,x)
    st=0;last=None                                                             # standing still = dead or stuck
    for a,x,y,c in P[::-1]:
        if last is not None and abs(x-last[0])+abs(y-last[1])>1.5:break
        last=(x,y);st=a
    return far+(alive if alive<N-20 else N)*.3,min(alive,st)
def go(tag):
    r=random.Random(tag);best=(0,0,None);t0=time.time();i=0
    while i<int(os.environ.get('GAMES','26')) and time.time()-t0<100:
        s=pat(r,best[2] if best[2] and r.random()<.75 else None);q,al=play(tag,'',s);i+=1
        if q>best[0]:best=(q,al,s)
    print(tag,i,round(best[0]),best[1],flush=True);return tag,dict(score=best[0],alive=best[1],keys=txt(best[2]))
if __name__=='__main__':
    R=json.load(open(O+'runs.json')) if os.path.exists(O+'runs.json') else {}
    with cf.ThreadPoolExecutor(3) as ex:
        for k,v in ex.map(go,sys.argv[1:] or T):R[k]=v;json.dump(R,open(O+'runs.json','w'))
