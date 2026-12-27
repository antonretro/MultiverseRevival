"""grid.py <video> <t,t,..>: where the game picture sits in the video and how big one game pixel is (from the steps between pixels)"""
import sys,subprocess,numpy as np
v=sys.argv[1];T=[float(t) for t in sys.argv[2].split(',')];w,h=[int(x) for x in subprocess.run(['ffprobe','-v','error','-select_streams','v','-show_entries','stream=width,height','-of','csv=p=0',v],capture_output=True,text=True).stdout.strip().split(',')[:2]]
A=np.stack([np.frombuffer(subprocess.run(['ffmpeg','-v','error','-ss',str(t),'-i',v,'-frames:v','1','-f','rawvideo','-pix_fmt','gray','-'],capture_output=True).stdout,np.uint8).reshape(h,w).astype(np.float32) for t in T])
print(v,w,h)
for name,ax,n in(('x',2,w),('y',1,h)):
    d=np.abs(np.diff(A,axis=ax)).sum(axis=(0,3-ax));d=d/ (np.convolve(d,np.ones(31)/31,'same')+1e-3);k=np.arange(1,n);best=[]
    for s in np.arange(4.0,5.0,.0005):
        z=(d*np.exp(2j*np.pi*k/s)).sum();best.append((abs(z)/len(k),s,(np.angle(z)/(2*np.pi)*s)%s))
    best.sort(reverse=True);print(name,'score %.3f step %.4f edges at %.2f'%best[0],'| next',['%.3f %.4f'%b[:2] for b in best[1:40:12]])
b=A.max(0);c=np.flatnonzero(b.max(0)>12);r=np.flatnonzero(b.max(1)>12);print('picture x',c[0],c[-1],'y',r[0],r[-1])
