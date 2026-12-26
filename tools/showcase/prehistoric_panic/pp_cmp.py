"""the level in the game (left) next to the video's map (right): pp_cmp.py x,y x,y ... (video tiles of the top left corner)"""
import sys,numpy as np,concurrent.futures as cf
from PIL import Image
sys.path[:0]=['C:/mvr_video/work/pp']
from shoot import run
from pp_fix import fix
LV='C:/mvr_video/out/levels/Prehistoric Panic.sfmb_map'
def one(a):
    x,y=a;g,r=run(LV,f'C:/mvr_video/shots/p{x}_{y}',dict(MVR_SHOT_TICKS='2',MVR_SHOT_AT='2',MVR_SHOT_CAM_X=str(x*16),MVR_SHOT_CAM_Y=str(y*16+96),MVR_SHOT_NOPLAY='1'));return Image.open(g[-1]).convert('RGB').resize((416,240),0) if g else print(a,(r.stdout+r.stderr)[-400:])
if __name__=='__main__':
    X=[tuple(int(q) for q in a.split(',')) for a in sys.argv[1:]]
    with cf.ThreadPoolExecutor(3) as ex:P=list(ex.map(one,X))
    V=Image.fromarray(fix(np.asarray(Image.open('pp/world.png'))).round().astype(np.uint8));im=Image.new('RGB',(1668,484*len(X)))
    for k,((x,y),p) in enumerate(zip(X,P)):
        if p:im.paste(p.resize((832,480),0),(0,k*484))
        im.paste(V.crop((28+x*16,y*16,28+x*16+416,y*16+240)).resize((832,480),0),(836,k*484))
    im.save('cmp.png')
