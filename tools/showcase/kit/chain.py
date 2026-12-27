"""chain.py <tag> <level> <until> <seconds> <seeds> <win files so far...> [+ <a game of the next room>]
The next room, searched from the whole game so far (not from a clean start): the result joins on exactly. pr/<tag>-chain.txt = the whole game up to there."""
import sys,os,re,subprocess,random
os.chdir('C:/mvr_video/work');tag,lev,until,sec,seeds=sys.argv[1:6];rest=sys.argv[6:]
o=f'pr/{tag}-chain.txt';b=f'pr/{tag}-cin.txt'
if not os.path.exists(b) or rest:subprocess.run([sys.executable,'kit/join.py',b,*[r for r in rest if r!='+']],check=True)
env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH'])
via=';'.join(x.split('#')[0].strip() for x in open(f'kit/{tag}.via') if x.split('#')[0].strip());P=[]
for s in range(int(seeds)):
    a=['./rs.exe',lev,'C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz','C:/mvr_2/data/ours','--seconds',sec,'--seed',str(random.randrange(1,9999)),'--pull',str((60,30,120)[s%3]),'--via',via,'--until',until,'--from',b]+os.environ.get('AREA_ARGS','').split()
    P.append(subprocess.Popen(a,stdout=open(f'pr/{tag}-c{s}.txt','w'),stderr=subprocess.DEVNULL,env=env))
for p in P:p.wait(int(sec)+60)
T=[open(f'pr/{tag}-c{s}.txt',errors='replace').read() for s in range(int(seeds))];far=lambda t:int((re.findall(r'farthest (-?\d+)',t) or [-99999])[-1])
win=[t for t in T if re.search(r'^FINISHED',t,re.M)]
if win:open(o,'w').write(win[0]);print(tag,re.search('FINISHED.*',win[0])[0])
else:
    t=max((t for t in T if '\nkeys ' in t),key=far);open(b,'w').write(t);print(tag,'farthest',far(t),'of',via.count(';')*2000+2000)
