"""trunc.py <in> <tick> <out>: a saved game up to that tick"""
import sys,re
i,n,o=sys.argv[1],int(sys.argv[2]),sys.argv[3];k=re.findall(r'^keys (\d+-\d+:.*)$',open(i).read(),re.M)[-1];r=[]
for q in k.split(';'):
    a,b,c=re.match(r'(\d+)-(\d+):(\w+)',q).groups()
    if int(a)<=n:r.append(f'{a}-{min(int(b),n)}:{c}')
open(o,'w').write('farthest 0\nkeys '+';'.join(r)+'\n')
