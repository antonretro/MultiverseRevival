"""onward.py <level> <before.txt or -> <until> <seconds> <via tag> <out.txt> [seeds=4]: the next area after a real game, quickest of the tries; out = the whole game so far"""
import sys,os,re,subprocess,random
os.chdir('C:/mvr_video/work');lev,bef,until,sec,tag,out=sys.argv[1:7];N=int(sys.argv[7]) if len(sys.argv)>7 else 4
env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH']);K=lambda t:[(int(a),int(b),c) for a,b,c in re.findall(r'(\d+)-(\d+):(\w+)',re.search(r'^keys (.*)$',t,re.M)[1])]
via=[x.split('#')[0].strip() for x in re.split(r'[;\n]',open(f'kit/{tag}.via').read()) if x.split('#')[0].strip()]
SLOW=float(os.environ.get('SLOW','8'));BEST=f'pr/on-{tag}-best.txt';P=[]
for s in range(N):
    a=[os.environ.get('RS','./rs3.exe'),lev,'C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz',*[d for d in os.environ.get('MVR_MORE','').split(';') if d],'C:/mvr_2/data/ours','--seconds',sec,'--seed',str(random.randrange(1,99999)),'--pull',str((60,120,30)[s%3]),'--via',';'.join(via),'--until',until]
    if bef!='-':a+=['--before',bef]
    if os.path.exists(BEST) and (s!=0 or os.environ.get("KEEP")):a+=['--from',BEST]        # one of them always starts afresh
    f=f'pr/on-{tag}-{s}.txt';P.append((f,subprocess.Popen(a,stdout=open(f,'w'),stderr=subprocess.DEVNULL,env=env)))
for f,p in P:p.wait(int(sec)+60)
def score(t):return int(re.findall(r'farthest (-?\d+)',t)[-1])-SLOW*K(t)[-1][1]          # a slow game loses to a quicker one: the clock runs
W=[];far=[];L=[(-9**9,'')]
if os.path.exists(BEST):t=open(BEST).read();L.append((score(t),t))
for f,p in P:
    t=open(f,errors='replace').read();m=re.search(r'^FINISHED in (\d+)',t,re.M)
    if m:W.append((int(m[1]),t))
    else:
        far+=re.findall(r'farthest (-?\d+)',t)[-1:]
        if '\nkeys ' in t and far:L.append((score(t),t))
if not W:
    if max(L)[1]:open(BEST,'w').write(max(L)[1])
    print(tag,'not through; farthest',far,'of',2000*len(via));sys.exit(1)
n,t=min(W);o=0;A=[]
if bef!='-':b=open(bef).read();o=int(re.search(r'FINISHED in (\d+)',b)[1]);A=[q for q in K(b) if q[0]<=o]
A+=[(a+o,b+o,c) for a,b,c in K(t)];open(out,'w').write(f'FINISHED in {o+n} ticks\nkeys '+';'.join(f'{a}-{b}:{c}' for a,b,c in A)+'\n');print(tag,'wins',sorted(w[0] for w in W),'whole game',o+n)
