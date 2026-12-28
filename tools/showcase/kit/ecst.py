import sys,numpy as np
from PIL import Image,ImageDraw
k,a,b,st,o=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]),int(sys.argv[4]),sys.argv[5]
F=np.load(f'C:/mvr_video/yt/ec/{k}.npy',mmap_mode='r');I=list(range(a,b,st));c=4
P={}
for n in 'ABCD':
    for kk,i,x in np.load(f'C:/mvr_video/yt/ec/{n}_pos.npy'):P[(chr(kk),int(i))]=(n,int(x))
g=Image.new('RGB',(c*418,((len(I)+c-1)//c)*212));d=ImageDraw.Draw(g)
for j,i in enumerate(I):
    x,y=j%c*418,j//c*212;g.paste(Image.fromarray(np.asarray(F[i])[30:240]),(x,y));d.text((x+150,y+2),f'{k}{i} {P.get((k,i))}',fill=(255,0,0))
g.save('C:/mvr_video/yt/ec/'+o)
