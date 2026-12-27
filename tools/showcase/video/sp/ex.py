"""silhouette video -> one bit per game pixel at 30 fps (packed), and a small colour picture list"""
import subprocess,sys,numpy as np
v,x0,sx,y0,sy=sys.argv[1],*map(float,sys.argv[2:6]);t0,dur=float(sys.argv[6]),float(sys.argv[7]);out=sys.argv[8];w,h=1920,1080
cx=np.floor(x0+(np.arange(416)+.5)*sx-.5).astype(int).clip(0,w-2);cy=np.floor(y0+(np.arange(240)+.5)*sy-.5).astype(int).clip(0,h-2)
p=subprocess.Popen(['ffmpeg','-v','error','-threads','3','-ss',str(t0),'-i',v,'-t',str(dur),'-f','rawvideo','-pix_fmt','rgb24','-'],stdout=subprocess.PIPE,bufsize=w*h*3);B=[];C=[];K=[];n=0
while 1:
    b=p.stdout.read(w*h*3)
    if len(b)<w*h*3:break
    f=np.frombuffer(b,np.uint8).reshape(h,w,3);q=f[cy][:,cx];g=q.max(2);m=g>44;B.append(np.packbits(m));C.append(np.median(q[m],0) if m.sum()>500 else (0,0,0))
    if n%10==0:K.append(q)
    n+=1
np.savez_compressed(out,b=np.array(B),c=np.array(C,np.uint8),k=np.array(K));print(out,n)
