"""area.py <tag> <level file> <enter, e.g. Sub1:1, or - or a saved game of the areas before> <until stage number, or -1 for the goal> <seconds> [seeds]
The finish search of one area of the whole level: Mario comes in as the pipe drops him and is done when he enters the next area.
Way points kit/<tag>.via (stage:x,y...). Goes on from pr/<tag>-best.txt. A win is kept in pr/<tag>-win.txt."""
import sys,os,re,subprocess
W='C:/mvr_video/work/';os.chdir(W);tag,lev,enter,until,sec=sys.argv[1:6];seeds=int(sys.argv[6]) if len(sys.argv)>6 else 1
env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH'])
via=[x.split('#')[0].strip() for x in re.split(r'[;\n]',open(f'kit/{tag}.via').read()) if x.split('#')[0].strip()]
far=lambda t:int((re.findall(r'farthest (-?\d+)',t) or [-99999])[-1]);b=f'pr/{tag}-best.txt';best=open(b).read() if os.path.exists(b) else None;P=[]
import random
for s in range(1,seeds+1):
    a=['./rs.exe',lev,'C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz','C:/mvr_2/data/ours','--seconds',sec,'--seed',str(random.randrange(1,9999)),'--pull',str((60,120,30)[s%3]),'--via',';'.join(via),'--until',until]
    if enter.endswith('.txt'):a+=['--before',enter]            # the areas so far, played for real before every try
    elif enter!='-':a+=['--enter',enter]
    a+=os.environ.get('AREA_ARGS','').split()                 # e.g. --form 11 (comes in as Cloud Mario) or --want 11 (must leave as one)
    if best:open(f'pr/{tag}-{s}.in','w').write(best);a+=['--from',f'pr/{tag}-{s}.in']
    P.append((s,subprocess.Popen(a,stdout=open(f'pr/{tag}-{s}.txt','w'),stderr=subprocess.DEVNULL,env=env)))
for s,p in P:p.wait(int(sec)+60)
T=[open(f'pr/{tag}-{s}.txt',errors='replace').read() for s,_ in P];win=[t for t in T if re.search(r'^FINISHED',t,re.M)]
if win:open(f'pr/{tag}-win.txt','w').write(win[0]);print(tag,re.search(r'FINISHED.*',win[0])[0])
else:
    T=[t for t in T if '\nkeys ' in t]+([best] if best else [])
    if T:t=max(T,key=far);open(b,'w').write(t);n=(far(t)+1500)//2000;print(tag,'farthest',far(t),'=',n,'of',len(via),'; next',via[min(n,len(via)-1)])
