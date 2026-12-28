import numpy as np
from PIL import Image
D='C:/mvr_video/yt/ec/art/'
def tops(n,least=6):
    a=np.asarray(Image.open(D+n+'_.png')).astype(int);o=a[...,3]>0;r,g,b=a[...,0],a[...,1],a[...,2];gr=o&(g>r+15)&(g>110);H,W=o.shape;R=[]
    # a ledge: 14+ of 16 px of a column are bright green in one row and stay so for 5 rows
    c=gr.reshape(H,W//16,16).mean(2)
    for x in range(W//16):
        y=0
        while y<H-5:
            if (c[y:y+5,x]>.8).all():
                e=y
                while e<H and c[e,x]>.45:e+=1
                R.append((x,y,e));y=e+1
            else:y+=1
    # join
    R.sort(key=lambda t:(t[1],t[0]));out=[]
    for x,y,e in sorted(R):
        for q in out:
            if q[1]==x-1 and abs(q[2]-y)<=6:q[1]=x;q[2]=min(q[2],y);q[3]=max(q[3],e);break
        else:out.append([x,x,y,e])
    return out
if __name__=='__main__':
    for n in 'ABC':
        print(n);print('  '.join(f'{a}-{b}:{y/16:.2f}..{e/16:.2f}' for a,b,y,e in tops(n)))
