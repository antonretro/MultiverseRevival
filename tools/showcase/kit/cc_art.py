import sys;sys.path.insert(0,'C:/mvr_video/work/kit')
from kb import *
from scipy import ndimage as nd
F=np.load(R+'cc/f.npy',mmap_mode='r')
def pos(n):
    with np.load(R+f'cc/{n}.npz') as z:return {int(i):tuple(int(v) for v in x) for i,x in zip(z['i'],z['x'])}
PA,PB,PD=pos('Asnap'),pos('Bsnap'),pos('Dpos')
def column(P,i,cx,y0,y1,hw=26):
    X,Y=P[i];x=5+cx*16-X;a=np.asarray(F[i])[y0:y1,x-hw:x+hw].astype(np.float32);r,g,b=a[...,0],a[...,1],a[...,2]
    m=((r>150)&(b<95)&(r>1.25*g))|((r>205)&(g>90)&(b<130));m=nd.binary_closing(np.pad(m,4),np.ones((4,4)))[4:-4,4:-4];m=nd.binary_fill_holes(m);lb,n=nd.label(m);k=nd.sum(m,lb,range(1,n+1));m=lb==1+int(np.argmax(k));return np.dstack([a,m*255.])
if __name__=='__main__':
    o=Image.new('RGB',(1500,760),(40,90,60));x=0
    for P,i,c in((PB,434,24),(PB,435,24),(PB,475,24),(PB,476,20),(PB,494,24),(PB,527,24),(PB,528,24),(PA,110,31),(PA,111,31),(PA,141,31),(PA,142,31)):
        if i not in P or not 30<5+c*16-P[i][0]<396:print('skip',i);continue
        p=column(P,i,c,74,214);im=Image.fromarray(p.clip(0,255).astype(np.uint8)).resize((104,280),0);o.paste(im,(x,0),im);ImageDraw.Draw(o).text((x,284),str((i,c)));x+=125
    # skull walker: every frame around its place, as seen
    x=0
    for P,i,c,cy in((PB,480,24,5),(PB,484,24,5),(PB,488,24,5),(PB,492,24,5),(PB,446,12,8),(PB,450,12,8),(PB,454,12,8)):
        px=5+(c-3)*16-P[i][0];a=np.asarray(F[i])[cy*16-8:cy*16+40,max(0,px):px+112];im=Image.fromarray(a).resize((a.shape[1]*2,a.shape[0]*2),0);o.paste(im,(x%1400,310+x//1400*110));ImageDraw.Draw(o).text((x%1400,410+x//1400*110),str((i,c)));x+=232
    o.save(R+'m.png')
