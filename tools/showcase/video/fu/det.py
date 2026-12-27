"""det.py: what stands in each cell of the dark areas: wall (grey), rain (teal digits), plants (matched pictures)"""
import numpy as np,pickle
from tl import S,G,cells
P=np.array(S[59:62,100:200].reshape(-1,3).mean(0))
def cut(y0,y1,x0,x1,t=30):
    q=S[y0:y1,x0:x1].copy();a=np.abs(q-P).sum(2)>t;return np.dstack([q,a*255.])
def gcut(y0,y1,x0,x1):
    q=G[y0:y1,x0:x1].copy();a=(q[...,2]>70);return np.dstack([q,a*255.])
SP=dict(on0=cut(96,112,104,168),on1=cut(112,128,104,168),warn0=cut(128,144,104,168,24),warn1=cut(144,160,104,168,24),amp0=cut(99,125,171,197),amp1=cut(99,125,203,229),lift=cut(144,160,168,216),plug=cut(128,144,216,224),
    spark=cut(144,160,216,224),rain=cut(128,144,168,200,34),tall=cut(120,160,224,240,34),short=gcut(184,208,96,112),sprout=gcut(200,208,232,240),
    white=[S[128:144,240+k*16:256+k*16].copy() for k in range(4)],wow0=cut(72,99,244,266),wow1=cut(72,99,277,299),sad0=cut(101,122,244,266),sad1=cut(101,122,277,299))
pickle.dump(SP,open('spr.pkl','wb'))
def plants(M,floor,dark=False):
    """places (type, mirrored, x px, floor row) of the plants on the floors"""
    lum=M.max(2);o=[]
    for t in('tall','short','sprout'):
        for f in(0,1):
            q=SP[t][:,::-1] if f else SP[t];a=q[...,3]>0;v=q[...,:3].max(2)*a;v=v if not dark else a*1.;h,w=a.shape;b=np.pad(v,((4,0),(3,3)));z=(b-b.mean())/b.std()
            for (cx,cy) in floor:
                for dx in(0,8):
                    x,y=cx*16+dx,cy*16
                    if y-h-4<0 or x<3 or x+w+3>M.shape[1]:continue
                    c=lum[y-h-4:y,x-3:x+w+3].astype(float);c=-np.minimum(c,40) if dark else c
                    if c.std()<1.5:continue
                    o.append((float((z*(c-c.mean())/c.std()).mean()),t,f,x,cy))
    o.sort(reverse=True);k=[]
    for s,t,f,x,y in o:
        if s<(.62 if t!='sprout' else .72):break
        if all(yy!=y or abs(x-xx)>=12 for _,_,_,xx,yy in k):k.append((round(s,2),t,f,x,y))
    return k
if __name__=='__main__':
    from PIL import Image
    W=Image.new('RGB',(1500,420),(90,40,120));x=4
    for n,p in SP.items():
        for q in(p if isinstance(p,list) else [p]):
            q=q if q.shape[2]==4 else np.dstack([q,np.full(q.shape[:2],255.)]);i=Image.fromarray(q.clip(0,255).astype(np.uint8)).resize((q.shape[1]*3,q.shape[0]*3),0);y=4+(x//1400)*150;W.paste(i,(x%1400,y),i);x+=q.shape[1]*3+10
    W.save('zz.png');res={}
    for K in 'ABC':
        z=np.load(f'm{K}.npz');M=z['m'].astype(np.float32);H=z['hi'].astype(np.float32);M,H=(M[4:],H[4:]) if K=='C' else (M,H);c=cells(M);h,w=c.shape[:2]
        if K=='B':sol=c.max(-1).reshape(h,w,-1);sol=(sol<20).mean(2)>.93
        else:q=c.reshape(h,w,-1,3).mean(2);sol=(q[...,0]/(q[...,2]+1)>.5)&(q[...,0]/(q[...,2]+1)<.9)&(q[...,1]/(q[...,2]+1)>.55);
        l=c.max(-1).reshape(h,w,-1);t=c.reshape(h,w,-1,3);rn=(l.std(2)/(l.mean(2)+2)>.38)&~sol if K!='B' else ((l<np.median(l,2)[...,None]*.8).mean(2)>.12)&~sol
        fl=[(x,y) for y in range(2,h) for x in range(w) if sol[y,x] and not sol[y-1,x]]+([] if h<15 or not 0 else [])
        pl=plants(M,fl,K=='B');res[K]=(sol,rn,pl);print(K,len(pl),pl)
        print('\n'.join(''.join('#' if sol[y,x] else ':' if rn[y,x] else ' ' for x in range(w)) for y in range(h)))
    pickle.dump(res,open('det.pkl','wb'))
