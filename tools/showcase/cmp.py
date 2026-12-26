"""the level in the game next to the video map: cmp.py x x x x (tiles)"""
import sys,os,numpy as np,concurrent.futures as cf
from PIL import Image,ImageDraw
from shoot import run
LV='C:/mvr_video/out/levels/Cinnamon Timbers.sfmb_map'
def one(x):
    g,r=run(LV,f'C:/mvr_video/shots/c{x}',dict(MVR_SHOT_TICKS='2',MVR_SHOT_AT='2',MVR_SHOT_CAM_X=str(x*16),MVR_SHOT_NOPLAY='1'));return Image.open(g[-1]).convert('RGB').resize((416,240),0) if g else print(x,(r.stdout+r.stderr)[-300:])
if __name__=='__main__':
    X=[int(a) for a in sys.argv[1:]]
    with cf.ThreadPoolExecutor(3) as ex:P=list(ex.map(one,X))
    V=Image.open('sharp_world.png');im=Image.new('RGB',(1668,484*len(X)));
    for k,(x,p) in enumerate(zip(X,P)):
        if p:im.paste(p.resize((832,480),0),(0,k*484))
        im.paste(V.crop((x*16,0,x*16+416,240)).resize((832,480),0),(836,k*484))
    im.save('cmp.png')
