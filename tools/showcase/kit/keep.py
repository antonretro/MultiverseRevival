"""keep.py <tag> <hand game n> <points> [last tick]: a hand-made end (hand.py) becomes the leg's best game, for the search to go on from"""
import sys,re
tag,n,pts=sys.argv[1:4];t=open(f'C:/mvr_video/work/pr/hd-{tag}-{n}.txt').read();K=[(int(a),int(b),k) for a,b,k in re.findall(r'(\d+)-(\d+):(\w+)',re.search(r'^keys (.*)$',t,re.M)[1])];e=int(sys.argv[4]) if len(sys.argv)>4 else 10**9
q=[(a,min(b,e),k) for a,b,k in K if a<=e];open(f'C:/mvr_video/work/pr/on-{tag}-best.txt','w').write(f'farthest {pts}\nkeys '+';'.join(f'{a}-{b}:{k}' for a,b,k in q)+'\n');print(tag,'kept to tick',q[-1][1])
