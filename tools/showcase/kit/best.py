"""best.py <tag> <level> <until> <seconds> <runs> <start game> <out>: several searches on from a saved game, keeps the quickest"""
import sys,os,re,subprocess,random,shutil
os.chdir('C:/mvr_video/work');tag,lev,until,sec,n,start,out=sys.argv[1:8]
env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH'])
via=';'.join(x.split('#')[0].strip() for x in open(f'kit/{tag}.via') if x.split('#')[0].strip());P=[]
src=open('kit/chain.py').read();extra=re.search(r"'--until',until,(.*?)\]",src)[1]
tick=lambda t:int((re.findall(r'FINISHED in (\d+) ticks',t) or [10**9])[0]);best=tick(open(out).read()) if os.path.exists(out) else 10**9
for s in range(int(n)):
    b=start;a=['./rs.exe',lev,'C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz','C:/mvr_2/data/ours','--seconds',sec,'--seed',str(random.randrange(1,99999)),'--pull',str((60,30,120)[s%3]),'--via',via,'--until',until]+list(eval('['+extra+']'))
    P.append(subprocess.Popen(a,stdout=open(f'pr/{tag}-b{s}.txt','w'),stderr=subprocess.DEVNULL,env=env))
for p in P:p.wait(int(sec)+60)
R=[]
for s in range(int(n)):
    t=open(f'pr/{tag}-b{s}.txt',errors='replace').read();k=tick(t);R.append(k)
    if k<best:best=k;shutil.copy(f'pr/{tag}-b{s}.txt',out)
print(tag,R,'best',best)
