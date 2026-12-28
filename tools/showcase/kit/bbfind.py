"""bbfind.py: every copy of every small piece in the maps -> found.pkl (map px, top left)"""
import sys;sys.path[:0]=['C:/mvr_video/work/kit']
import numpy as np,pickle
from scipy.signal import fftconvolve as F
from concurrent.futures import ProcessPoolExecutor
Y='C:/mvr_video/yt/l3/'
NAMES='ball ballc cactL cactR hangS hangL upS upL pot potc crownS crownG crownY crownYs rock dust sb1 sb2 ribs ribsF skull skullF hook hookF hookU chip chip2 chip3 chip4 bigC bigCF ribs2 ribs2F bigRibs bigChip'.split()
def lib():
    G=pickle.load(open(Y+'pieces.pkl','rb'));f=lambda p:p[:,::-1]
    G.update(cactR=f(G['cactL']),upS=G['hangS'][::-1],upL=G['hangL'][::-1],ribsF=f(G['ribs']),skullF=f(G['skull']),hookF=f(G['hook']),bigCF=f(G['bigC']),ribs2F=f(G['ribs2']),chip3=G['chip'][::-1],chip4=G['chip2'][::-1]);return G
def one(q):
    n,k=q;m=np.load(Y+n+'.npz')['m'].astype(np.float64);p=lib()[k];a=(p[...,3]>0).astype(float);c=p[...,:3].astype(float);h,w=a.shape;N=a.sum()
    if h>m.shape[0]:return n,k,[]
    pad=np.pad(m,((6,6),(10,10),(0,0)),constant_values=0);E=0
    for i in range(3):E=E+F(pad[...,i]**2,a[::-1,::-1],'valid')-2*F(pad[...,i],(c[...,i]*a)[::-1,::-1],'valid')+(c[...,i]**2*a).sum()
    E=np.sqrt(np.maximum(E,0)/N/3);R=[]
    while len(R)<90:
        y,x=np.unravel_index(E.argmin(),E.shape);e=E[y,x]
        if e>34:break
        R.append((int(x)-10,int(y)-6,round(float(e),1)));E[max(0,y-6):y+7,max(0,x-6):x+7]=999
    return n,k,R
if __name__=='__main__':
    D={};T=[(n,k) for n in('mA_1','mA_2','mA_3','mA_4','mB_5','mB_6','mB_7c') for k in NAMES]
    with ProcessPoolExecutor(4) as ex:
        for n,k,R in ex.map(one,T,chunksize=6):D.setdefault(n,{})[k]=R
    pickle.dump(D,open(Y+'found.pkl','wb'))
    for n in D:print(n,{k:len(v) for k,v in D[n].items() if v})
