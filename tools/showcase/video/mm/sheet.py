"""sheet.py out.png scale cols gain i,i,.. [x0,y0,x1,y1]: frames side by side"""
import sys,numpy as np;sys.path.insert(0,'.')
from PIL import Image,ImageDraw
import glob
pre=__import__('os').environ.get('PRE','mm/r');N=sorted(glob.glob(pre+'?.npy'));F=[np.load(n,mmap_mode='r') for n in N];L=np.cumsum([0]+[len(f) for f in F])
def get(i):f=np.searchsorted(L,i,'right')-1;return np.asarray(F[f][i-L[f]])
if __name__=='__main__':
    out,z,c,g=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]),float(sys.argv[4])
    I=[int(i) for i in sys.argv[5].split(',')] if ':' not in sys.argv[5] else list(range(*map(int,sys.argv[5].split(':'))));b=[int(v) for v in sys.argv[6].split(',')] if len(sys.argv)>6 else [0,0,416,240]
    w,h=(b[2]-b[0])*z,(b[3]-b[1])*z;r=-(-len(I)//c);W=Image.new('RGB',(c*(w+4),r*(h+4)));d=ImageDraw.Draw(W)
    for k,i in enumerate(I):
        q=(255*(get(i)[b[1]:b[3],b[0]:b[2]]/255.)**(1/g)).astype(np.uint8);x,y=k%c*(w+4),k//c*(h+4);W.paste(Image.fromarray(q).resize((w,h),0),(x,y));d.text((x+3,y+h-12),str(i),fill='yellow')
    W.save(out)
