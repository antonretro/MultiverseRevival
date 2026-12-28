"""shift.py <level> <before> <until> <tag> <old whole game> <old start tick> <old end tick> <from> <to> <step>: plays an old leg again after a wait of 0..n ticks (for bars that glide in another phase now); saves the first that works as pr/on-<tag>-best.txt or pr/<tag>.txt"""
import sys,os,re,subprocess
from concurrent.futures import ThreadPoolExecutor
os.chdir('C:/mvr_video/work');lev,bef,until,tag,old,a,b,f,t,st=sys.argv[1:];a,b,f,t,st=map(int,(a,b,f,t,st))
K=lambda x:[(int(p),int(q),c) for p,q,c in re.findall(r'(\d+)-(\d+):(\w+)',re.search(r'^keys (.*)$',x,re.M)[1])]
env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH']);leg=[(max(p,a+1)-a,min(q,b)-a,c) for p,q,c in K(open(old).read()) if q>a and p<=b]
via=';'.join(x.split('#')[0].strip() for x in re.split(r'[;\n]',open(f'kit/{tag}.via').read()) if x.split('#')[0].strip())
B=open(bef).read();o=int(re.search(r'FINISHED in (\d+)',B)[1]);BK=[q for q in K(B) if q[0]<=o]
def go(w):
    k=[(p+w,q+w,c) for p,q,c in leg];s=f'pr/sf-{tag}-{w}.txt';open(s,'w').write(f'FINISHED in {k[-1][1]} ticks\nkeys '+';'.join(f'{p}-{q}:{c}' for p,q,c in k)+'\n')
    r=subprocess.run([os.environ.get('RS','./rs3.exe'),lev,'C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz','C:/Users/Anthony/Downloads/Multiverse Revival/Data/v7.25','C:/mvr_2/data/ours','--seconds','0','--before',bef,'--until',until,'--from',s,'--via',via,'--check','--trace'],env=env,capture_output=True,text=True).stdout
    T=[l.split() for l in r.splitlines() if l.startswith('  at')];p=int(T[-1][8]) if T and T[-1][8].isdigit() else -1
    return w,'CHECKED' in r,p,len(T),k
def pt(l):return l
with ThreadPoolExecutor(3) as X:R=list(X.map(go,range(f,t,st)))
ok=[r for r in R if r[1]]
print('works:',[(r[0],r[3]) for r in ok][:10]);print('best others:',sorted([(r[2],r[3]-r[0],r[0]) for r in R if not r[1]],reverse=True)[:6])
if ok:
    w,_,_,n,k=min(ok,key=lambda r:r[3]);A=BK+[(p+o,q+o,c) for p,q,c in k if p<=n];open(f'pr/{tag}.txt','w').write(f'FINISHED in {o+n} ticks\nkeys '+';'.join(f'{p}-{q}:{c}' for p,q,c in A)+'\n');print('whole game',o+n)
