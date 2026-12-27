"""splice.py <out> <file:ticks> ...: saved games one after the other, each up to that many ticks"""
import sys,re
o=[];n=0
for a in sys.argv[2:]:
    f,m=a.rsplit(':',1);m=int(m);k=[l for l in open(f,errors='replace') if re.match(r'keys \d+-',l)][-1][5:].strip()
    for q in k.split(';'):
        x,y,c=re.match(r'(\d+)-(\d+):(\w+)',q).groups();x,y=int(x),min(int(y),m-1)
        if x<=y:o.append(f'{x+n}-{y+n}:{c}')
    n+=m
open(sys.argv[1],'w').write('farthest 0\nkeys '+';'.join(o)+'\n');print(n,'ticks')
