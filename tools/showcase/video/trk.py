"""trk.py <frames.npy,..> <out.npz> [every]: camera path over the joined frames, split where the picture breaks (fades, pipes, doors)
step by step: local contrast, then the best shift near the last one; 4 pieces at once"""
import sys,numpy as np
from concurrent.futures import ProcessPoolExecutor
from scipy.ndimage import uniform_filter
from scipy.fft import rfft2,irfft2
S=(384,640)
def frames(names):return [np.load(n,mmap_mode='r') for n in names]
def feat(a):
    g=np.log(a.astype(np.float32).sum(2)+20);m=uniform_filter(g,11);s=np.sqrt(uniform_filter((g-m)**2,11)+.0008);h=np.clip((g-m)/s,-2.5,2.5);M=np.ones((240,416),np.float32);M[8:36,8:64]=0;M[8:56,290:410]=0;M[8:42,190:228]=0
    return rfft2(h*M,S,workers=1),rfft2(h*h*M,S,workers=1),rfft2(M,S,workers=1),a[::3,::3].mean()
def run(q):
    names,I=q;F=frames(names);L=np.cumsum([0]+[len(f) for f in F]);get=lambda i:np.asarray(F[np.searchsorted(L,i,'right')-1][i-L[np.searchsorted(L,i,'right')-1]]);o=[];a=feat(get(I[0]))
    for i in I[1:]:
        b=feat(get(i));cc=lambda u,v:irfft2(u*np.conj(v),S,workers=1);n=cc(a[2],b[2]);v=np.where(n>30000,cc(a[0],b[0])/np.sqrt(np.maximum(cc(a[1],b[2])*cc(a[2],b[1]),1)),-1)
        R=40;w=np.block([[v[-R:,-R:],v[-R:,:R+1]],[v[:R+1,-R:],v[:R+1,:R+1]]]);y,x=np.unravel_index(w.argmax(),w.shape);o.append((i,x-R,y-R,w[y,x],w[R,R],b[3]));a=b
    return o
if __name__=='__main__':
    names=sys.argv[1].split(',');e=int(sys.argv[3]) if len(sys.argv)>3 else 2;N=sum(len(f) for f in frames(names));I=list(range(0,N,e));k=16;c=[I[max(0,len(I)*j//k-1):len(I)*(j+1)//k] for j in range(k)]
    with ProcessPoolExecutor(4) as x:o=sum(x.map(run,[(names,q) for q in c]),[])
    o=np.array(o);np.savez(sys.argv[2],o=o);bad=o[(o[:,3]<.35)|(o[:,5]<6)];print(len(o),'steps, weak',len(bad));r=[]
    for b in bad[:,0]:
        if r and b-r[-1][1]<=e*4:r[-1][1]=b
        else:r.append([b,b])
    print('breaks',[(int(a),int(b)) for a,b in r]);print('score',np.percentile(o[:,3],[2,10,50,90]).round(2))
