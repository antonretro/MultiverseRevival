"""vvstrip.py <map> <world> <v|h> <line cell> <from> <to>: where along the line the bar is, one text row per frame, half cells"""
import sys,numpy as np
from PIL import Image
V='C:/mvr_video/yt/vv/'
def strip(m,k,o,line,a,b,every=1):
    M=np.load(V+m+'f.npz')[k];P=np.load(V+m+'_pos.npz');A=np.concatenate([P['L'],P['V']]);x0,y0=A[:,2].min(),A[:,3].min();F={n:np.load(V+n+'.npy',mmap_mode='r') for n in 'abcd'};T0=dict(a=17,b=72,c=118,d=172);out=[]
    for n,i,x,y in P[k]:
        x-=x0;y-=y0;f=np.asarray(F[chr(n)][i]).astype(np.float32);l=int(line*16)
        X=(l-x-6,l-x+6) if o=='v' else (a*16-x,b*16-x);Y=(l-y-6,l-y+6) if o=='h' else (a*16-y,b*16-y)
        if o=='v' and not(4<=X[0] and X[1]<412) or o=='h' and not(0<=Y[0] and Y[1]<=240):continue
        s=''
        for u in range(a*2,b*2):
            q=(slice(l-y-5,l-y+5),slice(u*8-x,u*8-x+8)) if o=='h' else (slice(u*8-y,u*8-y+8),slice(l-x-5,l-x+5))
            if q[0].start<0 or q[1].start<3 or q[0].stop>240 or q[1].stop>413:s+=' ';continue
            p=f[q];s+='#' if ((p[...,0]>190)&(p[...,1]<120)&(p[...,2]<110)).sum()>5 else '.'
        out.append((chr(n)+str(i),s))
    for q in out[::every]:print(q[0].rjust(5),q[1])
if __name__=='__main__':
    m,k,o,l,a,b=sys.argv[1:7];print(m,k,o,l,'cells',a,'-',b);strip(m,k,o,float(l),int(a),int(b),int(sys.argv[7]) if len(sys.argv)>7 else 1)
