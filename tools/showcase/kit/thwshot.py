"""thwshot.py: a giant and a normal Thwomp over bricks, before and after the slam, in the real game"""
import sys,os;sys.path[:0]=['C:/mvr_2/tools/showcase','C:/mvr_video/work/kit'];os.environ['MVR_MORE']='C:/Users/Anthony/Downloads/Multiverse Revival/Data/v7.25'
import numpy as np
from kb import Area,rects,write
from shoot import run
from PIL import Image
a=Area(np.zeros((240,512,3),np.float32),set(),theme='X',env=0,pages=2,GameTheme='SMB3',Theme='Overworld',dy=1)
a.tile(121,*rects((0,13,31,14)));a.tile(1,*rects((0,7,5,7),(0,9,5,9)));a.enemy(3024,2.5*16,5*16,**(dict(PowerUp=True) if sys.argv[2]=='big' else {}))
write('Thwomps','test',[a],[(float(sys.argv[1])*16,12*16)],out='C:/mvr_video/work/thw.sfmb_map')
G=[]
for t in('114','122','160'):
    g,r=run('C:/mvr_video/work/thw.sfmb_map','C:/mvr_video/shots/thw'+t,dict(MVR_SHOT_TICKS=t,MVR_SHOT_AT=t,MVR_SHOT_INVINCIBLE='1'));G.append(g[-1]) if g else print((r.stdout+r.stderr)[-500:])
o=Image.new('RGB',(626*3,361))
for i,g in enumerate(G):o.paste(Image.open(g).convert('RGB').resize((624,360),0),(i*626,0))
o.save('C:/mvr_video/shots/thw_'+sys.argv[2]+'.png')
