# native 426x240 frames of one stage from the 1080p video, scaled by ffmpeg (area at 4.5x = centre pick below)
import subprocess,sys,numpy as np
V='C:/mvr_video/2025-02-03.mp4';t0,dur,fps,out=float(sys.argv[1]),float(sys.argv[2]),float(sys.argv[3]),sys.argv[4]
c=lambda n:np.array([int(round(4.5*k+PX)) for k in range(n)]);PX=.75;cx=c(426);PX=1.75;cy=c(240)
p=subprocess.Popen(['ffmpeg','-v','error','-threads','2','-ss',str(t0),'-i',V,'-t',str(dur),'-vf',f'fps={fps}','-f','rawvideo','-pix_fmt','rgb24','-'],stdout=subprocess.PIPE)
n=1920*1080*3;F=[]
while True:
    b=p.stdout.read(n)
    if len(b)<n:break
    f=np.frombuffer(b,np.uint8).reshape(1080,1920,3)
    a=[f[y][:,x].astype(np.uint16) for y in(cy,cy+1) for x in(cx,cx+1)]
    F.append((sum(a)//4).astype(np.uint8))
np.save(out,np.stack(F));print(out,len(F))
