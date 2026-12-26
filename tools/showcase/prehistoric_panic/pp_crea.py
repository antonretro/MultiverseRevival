"""cut the creatures from single clean frames"""
import sys;sys.path[:0]=['C:/mvr_video/work','C:/mvr_video/work/pp']
import numpy as np,pickle
from PIL import Image,ImageDraw
from pp_cut import cut,GR
from pp_fix import fix
F=np.load('C:/mvr_video/work/pp/f.npy',mmap_mode='r');P=np.load('C:/mvr_video/work/pp/pos.npy');A=np.load('C:/mvr_video/work/pp/g_p2.npy')
def fr(i,x0,y0,x1,y1):return np.asarray(F[i])[y0-P[i,1]:y1-P[i,1],x0-P[i,0]:x1-P[i,0]].astype(float)
def p2(i,x0,y0,x1,y1):return A[i][y0-160:y1-160,x0-653:x1-653].astype(float)
Q=dict(rexA=fr(46,205,204,234,240),rexB=fr(47,205,204,234,240),babyA=fr(56,261,220,286,240),babyB=fr(57,261,220,286,240),egg=fr(27,233,220,254,240),
  green0=fr(215,736,310,758,332),green1=fr(217,736,310,758,332),blue0=fr(168,674,118,699,142),blue1=fr(166,669,118,694,142),
  closed=p2(8,776,308,816,352),opened=p2(5,776,308,816,352),seg=fr(218,784,320,808,352))
if __name__=='__main__':
    o=Image.new('RGB',(1500,760),(200,60,200));d=ImageDraw.Draw(o);x=y=h=0;R={}
    for n,a in Q.items():
        p,(ox,oy)=cut(a,ref=[GR],d=44,sides='tlr');R[n]=(p,ox,oy)
        for k,q in enumerate((np.dstack([a,np.full(a.shape[:2],255.)]),p)):
            q=q.copy();q[...,:3]=fix(q[...,:3]);i=Image.fromarray(q.round().astype(np.uint8),'RGBA').resize((q.shape[1]*5,q.shape[0]*5),0)
            if x+i.size[0]>1500:x=0;y+=h+16;h=0
            o.paste(i,(x,y+12),i);d.text((x,y),n,fill='white');x+=i.size[0]+8;h=max(h,i.size[1])
    pickle.dump(R,open('C:/mvr_video/work/pp/crea.pkl','wb'));o.save('C:/mvr_video/work/m.png')
