"""peek.py <level> <out.png> <ticks before the end,...> <game> [<game>...]: the areas' games one after the other in the real program (the last may be unfinished)"""
import sys,re,os;sys.path[:0]=['C:/mvr_2/tools/showcase']
from shoot import run
from PIL import Image
lev,out,back=sys.argv[1:4];G=sys.argv[4:];o=[];n=0
for f in G:
    t=open(f,errors='replace').read();k=re.search(r'^keys (.*)$',t,re.M)[1];q=re.search(r'FINISHED in (\d+) ticks',t);e=max(int(a.split('-')[1].split(':')[0]) for a in k.split(';'));m=int(q[1]) if q else e
    for a in k.split(';'):
        x,y,c=re.match(r'(\d+)-(\d+):(\w+)',a).groups();x,y=int(x),int(y)
        if n and x<=60 and 'U' in c:
            z=min(y,60);d=c.replace('U','')
            if d:o.append(f'{x+n}-{z+n}:{d}')
            x=z+1
        if x<=y:o.append(f'{x+n}-{y+n}:{c}')
    n+=m
T=sorted(max(1,n-int(v)) for v in back.split(','));g,r=run(lev,'C:/mvr_video/shots/peek'+os.path.basename(out)[:-4],dict(MVR_SHOT_TICKS=str(max(T)+2),MVR_SHOT_AT=','.join(map(str,T)),MVR_SHOT_INPUT=';'.join(o)));g.sort(key=lambda p:int(re.findall(r'shot_0*(\d+)',p)[-1]));print(n,len(g),(r.stdout+r.stderr)[-200:] if not g else '')
i=Image.new('RGB',(1890,364*-(-len(g)//3)))
for q,p in enumerate(g):i.paste(Image.open(p).convert('RGB').resize((624,360),1),(q%3*630,q//3*364))
i.save(out)
