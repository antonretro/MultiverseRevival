import sys,re,numpy as np
from PIL import Image
from shoot import run
k=re.search(r'keys (\S+)',open('rs3.txt',errors='replace').read()).group(1);T=[int(a) for a in sys.argv[1].split(',')]
g,r=run('C:/mvr_video/out/levels/Prehistoric Panic.sfmb_map','C:/mvr_video/shots/play',dict(MVR_SHOT_TICKS=str(T[-1]),MVR_SHOT_AT=','.join(map(str,T)),MVR_SHOT_INPUT=k));print(len(g),(r.stdout+r.stderr)[-200:])
im=Image.new('RGB',(1668,484*((len(g)+1)//2)))
for i,x in enumerate(g):im.paste(Image.open(x).convert('RGB').resize((832,480),0),(i%2*836,i//2*484))
im.save('m.png')
