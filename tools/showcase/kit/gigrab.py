"""gigrab.py <video> <t0> <t1> <fps> <out.npy>: TheLBcats' "3 Levels" video (game pixel = 4.444 video pixels, from x 72, y 13.5): each game pixel is the mean of its four middle video pixels"""
import sys,subprocess,numpy as np
v,t0,t1,fps,o=sys.argv[1],float(sys.argv[2]),float(sys.argv[3]),float(sys.argv[4]),sys.argv[5];n=round((t1-t0)*fps);S=4.4435
p=subprocess.Popen(['ffmpeg','-v','error','-threads','2','-ss',str(t0),'-i',v,'-t',str(t1-t0),'-vf',f'fps={fps}','-f','rawvideo','-pix_fmt','rgb24','-'],stdout=subprocess.PIPE)
X=np.clip(np.array([int(72+S*(k+.5)-.5) for k in range(416)]),0,1918);Y=np.clip(np.array([int(13.5+S*(k+.5)-.5) for k in range(240)]),0,1078);M=np.lib.format.open_memmap(o,'w+',np.uint8,(n,240,416,3));c=0
while c<n:
    b=p.stdout.read(1920*1080*3)
    if len(b)<1920*1080*3:break
    f=np.frombuffer(b,np.uint8).reshape(1080,1920,3).astype(np.uint16);r=f[Y]+f[Y+1];M[c]=((r[:,X]+r[:,X+1]+2)//4).astype(np.uint8);c+=1
p.stdout.close();print(o,c,'of',n)
