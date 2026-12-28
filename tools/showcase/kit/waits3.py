"""waits3.py <level> <before> <via tag> <file> <T> <end> <w0> <w1> <step> [<plan after>]: the run in <file> with a pause of w ticks put in at tick T (keys after T come w later, up to tick <end>), then a plan"""
import sys,os,re,subprocess,concurrent.futures as cf
os.chdir('C:/mvr_video/work');lev,bef,tag,f,T,E,a,b,st=sys.argv[1:10];T=int(T);E=int(E);plan=sys.argv[10] if len(sys.argv)>10 else '_1';env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH'])
K=[(int(p),int(q),c) for p,q,c in re.findall(r'(\d+)-(\d+):(\w+)',re.search(r'^keys (.*)$',open(f).read(),re.M)[1])];via=';'.join(x.strip() for x in open(f'kit/{tag}.via') if x.strip())
def one(w):
    k=[(p,min(q,T),c) for p,q,c in K if p<=T]+[(max(p,T+1)+w,min(q,E)+w,c) for p,q,c in K if q>T and p<=E];t=E+w+1
    for q in plan.split(','):
        c,m=re.match(r'([A-Z_]+?)(\d*)$',q).groups();m=int(m)
        if c!='_':k.append((t,t+m-1,c))
        t+=m
    k.append((t,t,'D'));o=f'pr/w3-{tag}-{w}.txt';open(o,'w').write('NOT FINISHED in 1 s: 1 games, farthest 0\nkeys '+';'.join(f'{x}-{y}:{c}' for x,y,c in k)+'\n')
    r=subprocess.run(['./rs2.exe',lev,'C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz',*[d for d in os.environ.get('MVR_MORE','').split(';') if d],'C:/mvr_2/data/ours','--seconds','0','--before',bef,'--from',o,'--via',via,'--trace'],env=env,capture_output=True,text=True,errors='replace').stdout
    L=[l.split() for l in r.split('\n') if l.startswith('  at')];return w,f'{len(L)}/{t}',L and f'{L[-1][1]}:{float(L[-1][2])/16:.1f},{float(L[-1][3])/16:.1f} p{L[-1][7]}'
with cf.ThreadPoolExecutor(3) as ex:
    for r in ex.map(one,range(int(a),int(b),int(st))):print(*r,flush=True)
