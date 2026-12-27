"""nat.py <video> <x0> <stepx> <y0> <stepy> <t0> <seconds> <fps> <out.npy>: the video at the game's own 416x240, one pixel each (mean of the 2x2 video pixels in its middle)"""
import subprocess,sys,numpy as np
v=sys.argv[1];x0,sx,y0,sy,t0,dur,fps=map(float,sys.argv[2:9]);out=sys.argv[9]
w,h=[int(x) for x in subprocess.run(['ffprobe','-v','error','-select_streams','v','-show_entries','stream=width,height','-of','csv=p=0',v],capture_output=True,text=True).stdout.strip().split(',')[:2]]
cx=np.floor(x0+(np.arange(416)+.5)*sx-.5).astype(int).clip(0,w-2);cy=np.floor(y0+(np.arange(240)+.5)*sy-.5).astype(int).clip(0,h-2);N=int(dur*fps)
F=np.lib.format.open_memmap(out,'w+',np.uint8,(N,240,416,3))
p=subprocess.Popen(['ffmpeg','-v','error','-threads','3','-ss',str(t0),'-i',v,'-t',str(dur),'-vf',f'fps={fps}','-f','rawvideo','-pix_fmt','rgb24','-'],stdout=subprocess.PIPE,bufsize=w*h*3);n=0
while n<N:
    b=p.stdout.read(w*h*3)
    if len(b)<w*h*3:break
    f=np.frombuffer(b,np.uint8).reshape(h,w,3);F[n]=(sum(f[cy+j][:,cx+i].astype(np.uint16) for i in(0,1) for j in(0,1))//4).astype(np.uint8);n+=1
print(out,n,'of',N)
