"""tl.py: every cell of a dark map -> which lit tile it is. Library: the sheet of the bonus room, the lit goal area, and lit cells found in the map itself"""
import numpy as np
from PIL import Image
S=np.load('sheet.npy').astype(np.float32);G=np.load('goal.npy').astype(np.float32)
def cells(M,ox=0,oy=0):
    h,w=(M.shape[0]-oy)//16,(M.shape[1]-ox)//16;return M[oy:oy+h*16,ox:ox+w*16].reshape(h,16,w,16,3).transpose(0,2,1,3,4)
def fit(C,T):
    """best tile and gain for each cell; error as a share of the cell's own strength"""
    a=C.reshape(-1,768);b=T.reshape(-1,768);ab=a@b.T;bb=(b*b).sum(1);aa=(a*a).sum(1);g=np.clip(ab/bb,.02,1.6);e=aa[:,None]-2*g*ab+g*g*bb;e=np.sqrt(np.maximum(e,0)/(aa[:,None]+768*9.));i=e.argmin(1);r=np.arange(len(a));return i,g[r,i],e[r,i]
sheet=[S[64+y*16:80+y*16,104+x*16:120+x*16] for y in(0,1) for x in range(8) if (x,y)!=(6,1)]
if __name__=='__main__':
    T=np.stack(sheet)
    for K in 'AC':
        z=np.load(f'm{K}.npz')
        for key in('m','hi'):
            M=z[key].astype(np.float32);R=[]
            for ox in range(16):
                i,g,e=fit(cells(M,ox,0 if K=='A' else 4),T);R.append((int((e<.3).sum()),ox))
            print(K,key,sorted(R)[::-1][:3])
    q=cells(G[:240,:416]);i,g,e=fit(q,T);print(np.round(e.reshape(15,26)[8:],2))
