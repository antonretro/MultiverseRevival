"""when each short beam is on, by its colours: area A (yellow = on, red stripes = warning) and B (how black its row is)"""
import numpy as np
F=np.load('f.npy',mmap_mode='r')
A=[(10,4),(10,9),(28,4),(28,9),(36,4),(36,9),(50,11),(60,11),(68,7),(78,9),(84,9),(90,9),(100,7),(100,8),(110,7),(110,8),(120,8),(130,8),(140,9),(144,9),(148,9),(158,5),(162,5),(166,5),(176,5),(176,8),(184,5),(184,8)]
z=np.load('pA.npz');px={int(i):int(x) for i,x in zip(z['i'],z['p'][:,0])}
def runs(s):
    o=[];p=None
    for i,c in s:
        if o and o[-1][0]==c and i==p+1:o[-1][2]=i
        else:o.append([c,i,i])
        p=i
    return ' '.join(f'{c}{a}-{b}' for c,a,b in o)
if __name__=="__main__":
  for x,y in A:
      s=[]
      for i,cx in px.items():
          u=x*16-cx
          if 0<=u<=352:
              f=np.asarray(F[i])[y*16:y*16+16,u+8:u+56].astype(int);b=f.sum(2).max();Y=((f[...,0]>120)&(f[...,1]>.75*f[...,0])&(f[...,2]<.55*f[...,0])).mean();r=((f[...,0]>60)&(f[...,1]<.5*f[...,0])).mean();s.append((i,'#' if Y>.12 else 'w' if r>.05 else '.'))
      print('A',x,y,runs(s))
