"""glue.py <before> <leg> <ticks of the leg> <out>: a leg put behind a whole game"""
import sys,re
b,l,n,o=open(sys.argv[1]).read(),open(sys.argv[2]).read(),int(sys.argv[3]),sys.argv[4];m=int(re.search(r'FINISHED in (\d+)',b)[1]);K=lambda t:[(int(x),int(y),c) for x,y,c in re.findall(r'(\d+)-(\d+):(\w+)',re.search(r'^keys (.*)$',t,re.M)[1])]
A=[(x,min(y,m),c) for x,y,c in K(b) if x<=m]+[(x+m,min(y,n)+m,c) for x,y,c in K(l) if x<=n];open(o,'w').write(f'FINISHED in {m+n} ticks\nkeys '+';'.join(f'{x}-{y}:{c}' for x,y,c in A)+'\n');print(o,m+n)
