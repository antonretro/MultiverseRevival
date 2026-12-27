import numpy as np,pickle
def cl(n):
    z=np.load(f'mm/m{n}.npz');a=z['hi'].astype(np.float32);H,W=a.shape[0]//16,-(-a.shape[1]//16);b=np.zeros((H*16,W*16,3),np.float32);b[:,:a.shape[1]]=a[:H*16];c=b.reshape(H,16,W,16,3).transpose(0,2,1,3,4).reshape(H,W,256,3);s=c.sum(3);B=c[...,2]+1
    G=((c[...,1]/B<.74)&(c[...,0]/B>.72)&(s>45)).mean(2);L=((c[...,2]>90)&(c[...,1]/B>.55)&(c[...,1]/B<.9)&(c[...,0]/B<.75)&(c[...,0]/B>.45)).mean(2);P=((c[...,1]/B<.35)&(c[...,0]/B>.5)&(c[...,2]>80)).mean(2)
    K=((B/(c[...,1]+1)<1.62)&(c[...,1]>26)&(np.abs(c[...,0]-c[...,1])<14)).mean(2)
    o=[]
    for y in range(H):o.append(''.join('?' if s[y,x].max()<20 or (s[y,x]>0).mean()<.5 else '~' if P[y,x]>.4 else '#' if G[y,x]+L[y,x]>.62 and G[y,x]>.12 else ':' if K[y,x]>.62 else ',' if K[y,x]>.38 else '.' for x in range(W)))
    return o
if __name__=='__main__':
    for n in 'ABCDER':
        o=cl(n);print(n,len(o[0]),len(o));print('   '+''.join(str(x//10%10) if x%10==0 else ' ' for x in range(len(o[0]))))
        for y,l in enumerate(o):print('%2d '%y+l)
