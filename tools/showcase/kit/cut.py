"""cut.py <tag> <tick>: throws away everything after a tick of a leg's best game, so the search goes on from there (when a point was only brushed)"""
import re,sys
f=f'C:/mvr_video/work/pr/on-{sys.argv[1]}-best.txt';C=int(sys.argv[2]);k=[(int(a),int(b),c) for a,b,c in re.findall(r'(\d+)-(\d+):(\w+)',re.search(r'^keys (.*)$',open(f).read(),re.M)[1])]
open(f,'w').write('farthest 0\nkeys '+';'.join(f'{a}-{min(b,C)}:{c}' for a,b,c in k if a<=C)+'\n')
