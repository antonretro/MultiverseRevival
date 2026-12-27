"""steps.py <keys file> <from tick> [step]: plays a saved game and prints where Mario is every few ticks after that tick (LEVEL=... as try.sh)"""
import re,sys,subprocess
f,t0=sys.argv[1],int(sys.argv[2]);st=int(sys.argv[3]) if len(sys.argv)>3 else 12
k=re.search(r'^keys (.*)',open(f).read(),re.M)[1];P=[re.match(r'(\d+)-(\d+):(\w+)',p).groups() for p in k.split(';') if p.strip()]
P=[(int(a),int(b),c) for a,b,c in P];A=[p for p in P if p[1]<t0];B=[p for p in P if p[1]>=t0]
open('pr/part.txt','w').write('keys '+';'.join(f'{a}-{b}:{c}' for a,b,c in A)+'\n');last=A[-1][1]+1;s=['keys 0 1']
for a,b,c in B:
    if a-last-1>0:s.append(f'keys 0 {a-last-1}')
    n=b-a+1
    if a==last:n-=1
    while n>0:d=min(n,st);s.append(f'keys {c} {d}');n-=d
    last=b
open('pr/part.scr','w').write('\n'.join(s)+'\n');subprocess.run(['bash','kit/try.sh','pr/part.txt','pr/part.scr','pr/part.out'])
