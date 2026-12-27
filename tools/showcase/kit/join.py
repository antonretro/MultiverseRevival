"""join.py <out> <win file> <win file> ...: the areas' keys one after the other = one game of the whole level"""
import sys,re
o=[];n=0
for f in sys.argv[2:]:
    t=open(f).read();m=int(re.search(r'FINISHED in (\d+) ticks',t)[1]);k=re.search(r'^keys (.*)$',t,re.M)[1]
    for q in k.split(';'):
        a,b,c=re.match(r'(\d+)-(\d+):(\w+)',q).groups();a,b=int(a),int(b)
        if n and a<=60 and 'U' in c:                       # fresh out of a hanging pipe: Up would take him straight back in
            e=min(b,60);d=c.replace('U','')
            if d:o.append(f'{a+n}-{e+n}:{d}')
            a=e+1
        if a<=b:o.append(f'{a+n}-{b+n}:{c}')
    n+=m
open(sys.argv[1],'w').write('farthest 0\nkeys '+';'.join(o)+'\n');print(n,'ticks')
