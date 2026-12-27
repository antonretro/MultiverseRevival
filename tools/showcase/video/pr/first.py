import numpy as np
from PIL import Image,ImageDraw
def first(F,P,x,y,n=1):
    r=[]
    for i in range(len(F)):
        u,v=x*16-P[i][0],y*16-P[i][1]
        if 0<=u<=400 and 0<=v<=224 and not(v<44 and (u<72 or u>280 or 180<u<236)):
            r.append(i)
    return r
W=Image.new('RGB',(16*76,3*88));d=ImageDraw.Draw(W);k=0
for n,L in(('fA',[(12,19),(14,19),(23,15),(57,12),(57,16),(89,8),(91,8),(98,8),(91,2),(64,2),(101,2),(140,2),(161,18),(87,20),(82,18),(155,18)]),('fB',[(6,1),(7,1),(18,1),(19,1),(46,1),(47,1),(48,1),(75,4),(19,12),(65,12),(103,12),(57,7),(105,5)])):
    F=np.load(n+'.npy',mmap_mode='r');P=np.load(n+'.npz')['p']
    for x,y in L:
        r=first(F,P,x,y)
        for j in(r[2:3] if r else []):
            u,v=x*16-P[j][0],y*16-P[j][1];q=np.asarray(F[j])[max(0,v-4):v+20,max(0,u-4):u+20];W.paste(Image.fromarray(q).resize((72,72),0),(k%16*76,k//16*88));d.text((k%16*76,k//16*88+73),f'{n[1]}{x},{y}',fill='yellow')
        k+=1
W.save('zz.png')
