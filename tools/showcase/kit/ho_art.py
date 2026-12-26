import sys;sys.path.insert(0,'C:/mvr_video/work/kit')
from kb import *
from scipy import ndimage as nd
F=np.load(R+'ho/f.npy',mmap_mode='r');M=np.load(R+'ho/map.npy')[...,:3].astype(np.float32)
def camy(i):
    a=np.asarray(F[i])[60:190:3,20:410:5].astype(np.float32);return min((np.minimum(np.abs(M[y+60:y+190:3,20:410:5]-a).sum(2),120).mean(),y) for y in range(0,len(M)-240))[1]
def grab(i,x0,y0,x1,y1,thr=70):
    Y=camy(i);a=np.asarray(F[i])[y0:y1,x0:x1].astype(np.float32);d=np.abs(a-M[Y+y0:Y+y1,x0:x1]).sum(2)>thr;d=nd.binary_closing(np.pad(d,4),np.ones((3,3)))[4:-4,4:-4];d=nd.binary_fill_holes(nd.binary_opening(d,np.ones((2,2))));lb,n=nd.label(d,np.ones((3,3)));k=nd.sum(d,lb,range(1,n+1));d=lb==1+int(np.argmax(k));ys,xs=np.nonzero(d);return np.dstack([a,d*255.])[ys.min():ys.max()+1,xs.min():xs.max()+1]
def hive(i,cx,cy):
    """the hive barrel by its own outline: a rounded box with a small foot"""
    a=np.asarray(F[i])[cy-18:cy+20,cx-17:cx+17].astype(np.float32);y,x=np.mgrid[0:38,0:34];m=np.zeros((38,34),bool);m|=(((x-16.5)/14.6).__abs__()**3+((y-16)/15.).__abs__()**3)<=1;m|=(abs(x-16.5)<7.5)&(y>=29)&(y<34);return np.dstack([a,m*255.])
if __name__=='__main__':
    G=[]
    for q in((20,330,104,366,132),(22,330,104,366,132),(140,334,180,370,208),(170,168,95,204,123)):
        try:G.append(grab(*q)[:,::-1])
        except Exception as e:print(q,e)
    G+=[hive(320,160,99),hive(320,223,163),hive(140,165,189)];o=Image.new('RGB',(1600,320),(120,60,120));x=0
    for p in G:i=Image.fromarray(p.clip(0,255).astype(np.uint8)).resize((p.shape[1]*7,p.shape[0]*7),0);o.paste(i,(x,0),i);x+=i.width+12
    o.save(R+'ho2.png')
