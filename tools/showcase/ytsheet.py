"""ytsheet.py <video> <out.png> <every s> [t0] [t1]: overview with the time on each picture"""
import sys,subprocess,numpy as np
from PIL import Image,ImageDraw
v,o,s=sys.argv[1],sys.argv[2],float(sys.argv[3]);t0=float(sys.argv[4]) if len(sys.argv)>4 else 0;t1=float(sys.argv[5]) if len(sys.argv)>5 else 9999
b=subprocess.run(['ffmpeg','-v','error','-ss',str(t0),'-to',str(t1),'-i',v,'-vf',f'fps=1/{s},scale=320:180','-f','rawvideo','-pix_fmt','rgb24','-'],capture_output=True).stdout
F=np.frombuffer(b,np.uint8).reshape(-1,180,320,3);n=len(F);c=6;I=Image.new('RGB',(c*320,-(-n//c)*180));d=ImageDraw.Draw(I)
for i,f in enumerate(F):
    x,y=i%c*320,i//c*180;I.paste(Image.fromarray(f),(x,y));t=t0+i*s;d.rectangle((x,y,x+44,y+12),fill='black');d.text((x+2,y),f'{int(t//60)}:{t%60:04.1f}',fill='yellow')
I.save(o);print(n,I.size)
