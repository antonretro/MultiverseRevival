"""game against real video frames at the same camera: pp_fr.py frame,frame,..."""
import sys,numpy as np,concurrent.futures as cf
from PIL import Image
sys.path[:0]=['C:/mvr_video/work/pp']
from shoot import run
from pp_fix import fix
F=np.load('pp/f.npy',mmap_mode='r');P=np.load('pp/pos.npy');LV='C:/mvr_video/out/levels/Prehistoric Panic.sfmb_map'
def one(i):
    x,y=int(P[i,0])-28,int(P[i,1]);g,r=run(LV,f'C:/mvr_video/shots/f{i}',dict(MVR_SHOT_TICKS='2',MVR_SHOT_AT='2',MVR_SHOT_CAM_X=str(max(0,x)),MVR_SHOT_CAM_Y=str(y+96),MVR_SHOT_NOPLAY='1'));return np.asarray(Image.open(g[-1]).convert('RGB').resize((416,240),0))
if __name__=='__main__':
    I=[int(a) for a in sys.argv[1].split(',')]
    with cf.ThreadPoolExecutor(3) as ex:G=list(ex.map(one,I))
    im=Image.new('RGB',(1668,484*len(I)))
    for k,(i,g) in enumerate(zip(I,G)):
        d=max(0,28-int(P[i,0]));v=fix(np.asarray(F[i])).round().astype(np.uint8);im.paste(Image.fromarray(g).resize((832,480),0),(0,k*484));im.paste(Image.fromarray(v[:,d:d+416]).resize((min(416,426-d)*2,480),0),(836,k*484))
        m=v[:,d:d+416];w=min(m.shape[1],416);e=np.abs(m[:,:w].astype(int)-g[:,:w]).sum(2);print(i,P[i],'median difference',np.median(e),'close pixels %.3f'%(e<70).mean())
        gg=np.array([0,146,17]);                       # background shift: best match of the background alone
    im.save('cmp.png')
