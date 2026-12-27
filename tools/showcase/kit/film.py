"""film.py <tag> <t0> <t1> <step> [offset]: pictures of the best game of a search (after where.py): what happens at these ticks"""
import sys,re;sys.path[:0]=['C:/mvr_2/tools/showcase']
from shoot import run
from PIL import Image,ImageDraw
t,a,b,s=sys.argv[1],*map(int,sys.argv[2:5]);k=re.findall(r'^keys (.*)',open(f'C:/mvr_video/work/pr/{t}.look',errors='replace').read(),re.M)[-1].strip();T=list(range(a,b+1,s))
g,r=run(f'C:/mvr_video/work/solo_{t}.sfmb_map','C:/mvr_video/shots/film',dict(MVR_SHOT_TICKS=str(b),MVR_SHOT_AT=','.join(map(str,T)),MVR_SHOT_INPUT=k),'416x240');P=[Image.open(x).convert('RGB') for x in g];print(len(P),(r.stdout+r.stderr)[-200:] if not P else '')
c=4;o=Image.new('RGB',(c*418,-(-len(P)//c)*242))
for i,p in enumerate(P):ImageDraw.Draw(p).text((4,226),str(T[i]),fill='yellow');o.paste(p.resize((416,240),0),(i%c*418,i//c*242))
o.save('C:/mvr_video/work/film.png')
