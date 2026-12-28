"""waits2.py <level> <before> <via tag> <T> <file> <w0> <w1> <step> <plan> [<plan>...]: like waits.py for several plans at once (plan: J12,LJ16,_5,L40; W = the wait); prints ticks lived, last place, way points passed"""
import sys,os,re,subprocess,concurrent.futures as cf
os.chdir('C:/mvr_video/work');lev,bef,tag,T,f,a,b,st=sys.argv[1:9];T=int(T);env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH'])
K=[(int(p),int(q),c) for p,q,c in re.findall(r'(\d+)-(\d+):(\w+)',re.search(r'^keys (.*)$',open(f).read(),re.M)[1])];K=[(p,min(q,T),c) for p,q,c in K if p<=T];via=';'.join(x.strip() for x in open(f'kit/{tag}.via') if x.strip())
def one(j):
    n,plan,w=j;t=T+1;k=list(K)
    for q in plan.split(','):
        c,m=re.match(r'([A-Z_]+?)(\d*)$',q).groups();m=w if c=='W' else int(m)
        if m and c not in('_','W'):k.append((t,t+m-1,c))
        t+=m
    k.append((t,t,'D'))
    o=f'pr/w2-{tag}-{n}-{w}.txt';open(o,'w').write('keys '+';'.join(f'{x}-{y}:{c}' for x,y,c in k)+'\n')
    r=subprocess.run(['./rs2.exe',lev,'C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz',*[d for d in os.environ.get('MVR_MORE','').split(';') if d],'C:/mvr_2/data/ours','--seconds','0','--before',bef,'--from',o,'--via',via,'--trace'],env=env,capture_output=True,text=True,errors='replace').stdout
    L=[l.split() for l in r.split('\n') if l.startswith('  at')];m=re.search(r'goes on from (\d+)',r);return n,w,f'{len(L)}/{t}',L and f'{float(L[-1][2])/16:.1f},{float(L[-1][3])/16:.1f} p{L[-1][7]}'
J=[(n,p,w) for n,p in enumerate(sys.argv[9:]) for w in range(int(a),int(b),int(st))]
with cf.ThreadPoolExecutor(3) as ex:
    for r in ex.map(one,J):print(*r,flush=True)
