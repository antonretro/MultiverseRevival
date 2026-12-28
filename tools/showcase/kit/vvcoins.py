"""coins of both worlds: a cell counts when a coin stands in it for some frames; which also gives those out of a block a miss (they move)"""
import numpy as np
V='C:/mvr_video/yt/vv/';F={n:np.load(V+n+'.npy',mmap_mode='r') for n in 'abcd'}
for m in('H1','H2','T'):
    P=np.load(V+m+'_pos.npz');A=np.concatenate([P['L'],P['V']]);x0,y0=A[:,2].min(),A[:,3].min()
    for k in 'LV':
        C={};S={}
        for n,i,x,y in P[k]:
            x-=x0;y-=y0;f=np.asarray(F[chr(n)][i]).astype(int);o=(f[...,0]>215)&(f[...,1]>125)&(f[...,1]<205)&(f[...,2]<140)&(f[...,2]>30);o[:44,:70]=0;o[:40,288:]=0
            for cy in range(-(-y//16),(y+240)//16):
                for cx in range(-(-(x+3)//16),(x+413)//16):
                    X,Y=cx*16-x,cy*16-y
                    if Y<(44 if X<70 else 40 if X>276 else 8):continue
                    q=o[Y:Y+16,X:X+16];S[cx,cy]=S.get((cx,cy),0)+1
                    if q[:,5:11].sum()>14 and q[:,:2].sum()+q[:,14:].sum()<4 and q[0].sum()<5:C[cx,cy]=C.get((cx,cy),0)+1
        print(m,k,sorted((c,v,S[c]) for c,v in C.items() if v>=4))
