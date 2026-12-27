import sys,numpy as np;sys.path.insert(0,'.')
from trk import frames
from scipy.ndimage import uniform_filter
from concurrent.futures import ProcessPoolExecutor
N=['mm/r0.npy','mm/r1.npy','mm/r2.npy']
def fold(a,t=16):
    a=a.astype(np.float32);b=a[...,2]+1;g=(a[...,1]/b<.72)&(a[...,0]/b>.72)&(a.sum(2)>45);g[:60]=0;l=np.log(a.sum(2)+15);w=uniform_filter(g.astype(np.float32),9);m=uniform_filter(l*g,9)/np.maximum(w,.01);h=np.where(g&(w>.8),l-m,0).clip(-1,1);k=(h!=0)*1.
    H=np.zeros((t,t));C=H.copy()
    for y in range(0,240,t):
        for x in range(0,416,t):H+=h[y:y+t,x:x+t];C+=k[y:y+t,x:x+t]
    return H/np.maximum(C,1),C.min()
def one(q):
    I=q;F=frames(N);L=np.cumsum([0]+[len(f) for f in F]);return [(i,)+fold(np.asarray(F[np.searchsorted(L,i,'right')-1][i-L[np.searchsorted(L,i,'right')-1]])) for i in I]
if __name__=='__main__':
    z=np.load('mm/mA.npz');R=np.zeros((16,16))
    ff=lambda H,x,y:np.roll(H,(y%16,x%16),(0,1))
    with ProcessPoolExecutor(4) as ex:
        A=one(list(z['i'][::12]));P=dict(zip(z['i'],z['p']))
        for i,H,c in A:R+=ff(H,*P[i])
        R=(R-R.mean())/R.std();fr=np.fft.fft2(R)
        for n in sys.argv[1:]:
            z=np.load(f'mm/m{n}.npz');I=z['i'];p=z['p'].copy();r=sum(ex.map(one,[list(I[k::8]) for k in range(8)]),[]);r=dict((i,(H,c)) for i,H,c in r);e=np.zeros((len(I),3))
            for k,i in enumerate(I):
                H=r[i][0];H=(H-H.mean())/(H.std()+1e-6);C=np.fft.ifft2(fr*np.conj(np.fft.fft2(H))).real/256
                d=np.array(np.unravel_index(C.argmax(),C.shape));e[k]=((d[1]-p[k,0]+8)%16-8,(d[0]-p[k,1]+8)%16-8,C.max())
            print(n,'fit',np.percentile(e[:,2],[5,25,50]).round(2));[print(int(I[k]),p[k].tolist(),e[k].round(2).tolist()) for k in range(0,len(I),max(1,len(I)//26))];np.savez(f'mm/e{n}.npz',e=e)
