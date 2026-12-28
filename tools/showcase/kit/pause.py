"""pause.py <level> <out> <game that comes before> <win game of the next area> <until stage, -1 = goal> <pauses from,to,step>: joins the next area's game with a
short wait in front (his speed and the creatures' timing settle), tries many waits, keeps the first that comes through. A trace says how far each got."""
import sys,re,os,subprocess,concurrent.futures as cf
os.chdir('C:/mvr_video/work');lev,out,pre,win,until,r=sys.argv[1:7];env=dict(os.environ,SDL_AUDIODRIVER='dummy',PATH='C:/mingw64/bin;'+os.environ['PATH'])
def load(f):t=open(f).read();return int(re.search(r'FINISHED in (\d+) ticks',t)[1]),[(int(a),int(b),c) for a,b,c in re.findall(r'(\d+)-(\d+):(\w+)',re.search(r'^keys (.*)$',t,re.M)[1])]
n,A=load(pre);m,B=load(win);A=[q for q in A if q[0]<=n]
def go(p):
    K=A+[(n+1,n+p,'B')]+[(a+n+p,b+n+p,c) for a,b,c in B];f=f'pr/ps{p}.txt';open(f,'w').write(f'FINISHED in {n+p+m} ticks\nkeys '+';'.join(f'{a}-{b}:{c}' for a,b,c in K)+'\n')
    t=subprocess.run(['./rs.exe',lev,'C:/Users/Anthony/Downloads/SFMB-DEMO2.1','C:/mvr_video/dz','C:/mvr_2/data/ours','--seconds','1','--from',f,'--check','--trace'],capture_output=True,text=True,env=env,timeout=50).stdout
    T=[l.split() for l in t.splitlines() if l.startswith('  at')];ok='the saved game finishes' in t if until=='-1' else any(l[1]==until for l in T[n+p+5:]);e=next((i for i in range(n+p+5,len(T)) if T[i][1]==until),None) if until!='-1' else len(T);return ok,p,e,len(T)-n,T[-1][1:4]
P=list(range(*map(int,r.split(','))))
with cf.ThreadPoolExecutor(4) as ex:R=list(ex.map(go,P))
W=[q for q in R if q[0]]
for q in R:print(q)
if W:
    q=min(W,key=lambda q:q[2]);t=open(f'pr/ps{q[1]}.txt').read();k=q[2]+1 if until!='-1' else q[2];open(out,'w').write(re.sub(r'FINISHED in \d+',f'FINISHED in {k}',t,1));print('kept wait',q[1],'ticks',k)
for p in P:os.remove(f'pr/ps{p}.txt')
