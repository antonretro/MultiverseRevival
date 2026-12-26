import numpy as np
from PIL import Image
F=np.load('ct10.npy',mmap_mode='r');P=np.load('ct10_pos.npy').round().astype(int)
def crop(i,cx,cy):return np.asarray(F[i][cy-10:cy+10,cx-11:cx+11]).astype(float)
lum=lambda a:a@np.array([.3,.59,.11])
ref=(162,int(43.1*16)-P[162,0],134);R=crop(*ref);S=[R]
for i,t,y in[(161,43.3,134),(163,43,134),(164,42.7,134),(165,42.5,134),(167,42.2,134)]+[(k,q,198) for k,q in((198,50.6),(199,50.7),(200,50.8),(201,51.2),(202,51.4),(203,51.5),(204,51.8),(205,51.8),(206,52.0),(207,52.2))]:
    x0=int(t*16)-P[i,0];b=(1e9,)
    for dx in range(-14,15):
        for dy in range(-5,6):
            if not(12<=x0+dx<F.shape[2]-12):continue
            c=crop(i,x0+dx,y+dy);e=np.abs(lum(c)[4:15,5:17]-lum(R)[4:15,5:17]).mean()
            if e<b[0]:b=(e,dx,dy)
    print(i,[round(float(v),1) for v in b])
    if b[0]<26:S.append(crop(i,x0+b[1],y+b[2]))
A=np.median(S,0);D=np.std(S,0).sum(2);np.savez('goom.npz',A=A,D=D)
o=Image.new('RGB',(1500,560));up=lambda a:Image.fromarray(np.clip(a,0,255).astype(np.uint8)).resize((528,480),0)
o.paste(up(A),(0,0));o.paste(up(np.dstack([D]*3)*2),(540,0));o.save('m.png');print(len(S))
