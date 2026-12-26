"""every video frame of a short moment, zoomed: hi.py <t0> <seconds> <x0 y0 x1 y1 in 416x240 px> <out>"""
import subprocess,sys,numpy as np
from PIL import Image,ImageDraw
t0,dur=float(sys.argv[1]),float(sys.argv[2]);x0,y0,x1,y1=map(int,sys.argv[3:7])
r=subprocess.run(['ffmpeg','-v','error','-ss',str(t0),'-i','C:/mvr_video/2025-02-03.mp4','-t',str(dur),'-vf','scale=1280:720','-f','rawvideo','-pix_fmt','rgb24','-'],capture_output=True).stdout
F=np.frombuffer(r,np.uint8).reshape(-1,720,1280,3);print(len(F))
k=1280/416;W=int((x1-x0)*k);H=int((y1-y0)*k);n=len(F);c=max(1,1800//W);o=Image.new('RGB',(c*W,(n+c-1)//c*(H+14)));d=ImageDraw.Draw(o)
for i,f in enumerate(F):o.paste(Image.fromarray(f[int(y0*k):int(y0*k)+H,int(x0*k):int(x0*k)+W]),(i%c*W,i//c*(H+14)+14));d.text((i%c*W+3,i//c*(H+14)+1),str(i),fill='white')
o.save(sys.argv[7])
