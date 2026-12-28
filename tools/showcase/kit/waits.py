"""waits.py <level> <before> <until> <via tag> <keys kept up to tick T> <file> <after: a key plan like J12,LJ16,L40> <w0> <w1> <step>: the same run with a pause of w ticks before the plan; prints how far each got"""
import sys,os,re,subprocess,concurrent.futures as cf
os.chdir('C:/mvr_video/work');lev,bef,until,tag,T,f,plan,a,b,st=sys.argv[1:11];T=int(T);env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH'])
K=[(int(p),int(q),c) for p,q,c in re.findall(r'(\d+)-(\d+):(\w+)',re.search(r'^keys (.*)$',open(f).read(),re.M)[1])];K=[(p,min(q,T),c) for p,q,c in K if p<=T];via=';'.join(x.strip() for x in open(f'kit/{tag}.via') if x.strip())
def one(w):
    t=T+1+w;k=list(K)
    for q in plan.split(','):c,n=re.match(r'([A-Z_]+)(\d+)',q).groups();n=int(n);(c!='_') and k.append((t,t+n-1,c));t+=n
    o=f'pr/w-{tag}-{w}.txt';open(o,'w').write('keys '+';'.join(f'{x}-{y}:{c}' for x,y,c in k)+'\n')
    r=subprocess.run(['./rs.exe',lev,'C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz',*[d for d in os.environ.get('MVR_MORE','').split(';') if d],'C:/mvr_2/data/ours','--seconds','0','--before',bef,'--until',until,'--from',o,'--via',via,'--trace'],env=env,capture_output=True,text=True,errors='replace').stdout
    L=[l.split() for l in r.split('\n') if l.startswith('  at')];return w,(L[-1][1:4]+[L[-1][7]] if L else None),re.findall(r'farthest (-?\d+)',r)[-1:]
with cf.ThreadPoolExecutor(3) as ex:
    for r in ex.map(one,range(int(a),int(b),int(st))):print(*r)
