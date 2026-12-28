"""addend.py <tag> <tick> <keys, e.g. 20:J;30:JU>: cuts the best game at that tick and adds keys by hand -> pr/<tag>-best.txt"""
import sys,re
tag,n,add=sys.argv[1],int(sys.argv[2]),sys.argv[3];p=f'C:/mvr_video/work/pr/{tag}-best.txt';t=open(p).read();o=[]
for q in re.search(r'^keys (.*)$',t,re.M)[1].split(';'):
    a,b,c=re.match(r'(\d+)-(\d+):(\w+)',q).groups()
    if int(a)<=n:o.append(f'{a}-{min(int(b),n)}:{c}')
for q in add.split(';'):
    k,c=q.split(':');k=int(k)
    if c!='-':o.append(f'{n+1}-{n+k}:{c}')
    n+=k
open(p,'w').write('farthest 0\nkeys '+';'.join(o)+'\n')
