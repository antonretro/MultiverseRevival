import sys;sys.path.insert(0,'pp')
from cave import *
for n,rx in(('C',.667),('A',.667)):
    B=build(n,rx,0,6);k,c=quant(B);v=np.where(k[...,None]<0,np.array([255,0,255]),(k*14).clip(0,255)[...,None].repeat(3,2)).astype(np.uint8)[:260];Image.fromarray(v).resize((1536,780),0).save(f'pp/cv{n}.png')
for ry in(0,.33,.5,.667,.8,1):
    B=build('D',.667,ry,14);m=B.sum(0);u=(B*np.arange(24)[:,None,None]).sum(0)/np.maximum(m,1);v=(B*(np.arange(24)[:,None,None]-u)**2).sum(0)/np.maximum(m,1);print('D ry',ry,round(float(v[m>4].mean()),2),int((m>4).sum()))
