import numpy as np
_p=np.array([((9,9,6),(0,0,0)),((250,250,250),(255,255,255)),((3,194,9),(0,200,0)),((6,108,10),(0,116,0)),((231,192,40),(248,216,31)),((204,151,60),(216,160,54))],float)
_x,_y=_p[:,0]/255,_p[:,1]/255;_A=np.c_[_x,np.ones(len(_x))];_l=.03
K=np.linalg.solve(_A.T@_A+_l*np.eye(4),_A.T@(_y-_x))
def fix(a):
    v=np.asarray(a,float)/255;return np.clip((v+np.concatenate([v,np.ones(v.shape[:-1]+(1,))],-1)@K)*255,0,255)
if __name__=='__main__':
    for c in((7,194,14),(152,114,86),(114,85,56),(238,190,186),(5,146,31),(231,192,40),(9,9,6)):print(c,fix(np.array(c)).round())
