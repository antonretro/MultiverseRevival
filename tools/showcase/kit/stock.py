import glob,os,json,sys,hashlib,time
sys.path.insert(0,'C:/mvr_video/work/kit')
import numpy as np;from PIL import Image;from crisp import unpack
from multiprocessing import Pool
B='C:/Users/Anthony/Downloads/Multiverse Revival/Data/'
def sheets():
    seen=set();o=[]
    for st in('SMB3','SMW','SMB','YoshiIsland','SMAS','SMB2'):
        for p in glob.glob(B+f'*/Resources/GameThemes/{st}/Sprite/*.png')+(glob.glob(B+'*/Resources/Sprite/E*.png') if st=='SMB' else []):
            n=os.path.basename(p)
            if not (n.startswith('E_') or n.startswith('Enemy')):continue
            h=hashlib.md5(open(p,'rb').read()).hexdigest()
            if h not in seen:seen.add(h);o.append(p)
    return o
T=[]
for f in sorted(glob.glob('C:/mvr_video/dz/Resources/EnemyLibrary/*.json')):
    if f.endswith('index.json'):continue
    a=unpack(json.load(open(f))['Texture'][0])
    if a.shape[0]*a.shape[1]>3000:continue
    for s in(0,1):T.append((os.path.basename(f)[:-5],a[:,::-1] if s else a))
def job(p):
    S=np.asarray(Image.open(p).convert('RGBA')).astype(np.float32);H,W=S.shape[:2]
    if H*W>1200000:return p,[]
    fs=(H+48,W+48);al=(S[...,3]>127)*1.;Y=[S[...,c]*al for c in range(3)];FA=np.fft.rfft2(al,fs);FY=[np.fft.rfft2(y,fs) for y in Y];FQ=np.fft.rfft2(sum(y*y for y in Y),fs);r=[]
    for n,t in T:
        m=(t[...,3]>127)*1.;h,w=m.shape
        if h>H or w>W:continue
        c=lambda F,k:F*np.conj(np.fft.rfft2(k,fs))
        e=np.fft.irfft2(c(FQ,m)-2*sum(c(FY[i],t[...,i]*m) for i in range(3)),fs)[:H-h+1,:W-w+1]+sum(((t[...,i]*m)**2).sum() for i in range(3))
        k=np.unravel_index(np.argmin(e),e.shape);r.append((float(np.sqrt(max(e[k],0)/m.sum()/3)),n,int(k[1]),int(k[0])))
    return p,r
if __name__=='__main__':
    P=sheets();print(len(P),'sheets');best={};t0=time.time()
    with Pool(5) as q:
        for p,r in q.imap_unordered(job,P,4):
            for e,n,x,y in r:
                if n not in best or e<best[n][0]:best[n]=(round(e,1),p.replace(B,'').replace('Resources/GameThemes/',''),x,y)
            if time.time()-t0>95:print('time');break
    for n,b in sorted(best.items(),key=lambda v:v[1][0]):print(n,b)
