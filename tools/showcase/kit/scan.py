"""scan.py <level> <before|-> <until> <tag> <cut> "<keys with W = the wait>" <from> <to> <step> [x: only show when he gets past it]: one hand-made end after a cut, for many waiting times; prints how far he gets, alive, and his hearts. Kept as pr/sc-<tag>-<wait>.txt (move with keep.py <tag> ... after copying to pr/hd-<tag>-0.txt)"""
import sys,re,subprocess,os
from concurrent.futures import ThreadPoolExecutor
os.chdir('C:/mvr_video/work');lev,bef,until,tag,cut,keys,a,b,st=sys.argv[1:10];cut=int(cut);show=float(sys.argv[10]) if len(sys.argv)>10 else -1
env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH']);K=lambda t:[(int(x),int(y),c) for x,y,c in re.findall(r'(\d+)-(\d+):(\w+)',t)]
t=re.search(r'^keys (.*)$',open(f'pr/on-{tag}-best.txt').read(),re.M)[1];via=';'.join(x.split('#')[0].strip() for x in open(f'kit/{tag}.via') if x.split('#')[0].strip())
def run(w):
    end=re.sub(r'W(\+\d+)?',lambda m:str(w+int(m[1] or 0)),keys);q=[(x,min(y,cut),k) for x,y,k in K(t) if x<=cut]+[(cut+x+1,cut+y+1,k) for x,y,k in K(end)];f=f'pr/sc-{tag}-{w}.txt'
    open(f,'w').write(f'farthest 0\nFINISHED in {q[-1][1]} ticks\nkeys '+';'.join(f'{x}-{y}:{k}' for x,y,k in q)+'\n')
    o=subprocess.run([os.environ.get('RS','./rs3.exe'),lev,'C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz',*[d for d in os.environ.get('MVR_MORE','').split(';') if d],'C:/mvr_2/data/ours','--seconds','0',*([] if bef=='-' else ['--before',bef]),'--until',until,'--from',f,'--trace','--via',via],capture_output=True,text=True,env=env,timeout=100).stdout
    T=[l.split() for l in o.splitlines() if l.startswith('  at')];n=q[-1][1];T=T[-(n-cut+4):] if len(T)<n else T[cut:n+4];return w,T
with ThreadPoolExecutor(3) as p:
    for w,T in p.map(run,range(int(a),int(b),int(st))):
        if not T:print(w,'nothing');continue
        X=[float(l[2])/16 for l in T];Y=[float(l[3])/16 for l in T];i=X.index(max(X))
        if max(X)>show:print(w,'far %.1f,%.1f at %d'%(X[i],Y[i],i),'end %.1f,%.1f'%(X[-1],Y[-1]),'hearts',T[-1][-1],'stage',T[-1][1])
