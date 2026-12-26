import sys, numpy as np
sys.path.insert(0, r"E:\mvr_tmp\showcase_stages\work")
import track
def trk(F, y0=30, RX=48, RY=24):
    pos=[(0,0)]; sc=[1.0]; X=Y=0
    for i in range(1,len(F)):
        A,B=F[i-1],F[i]; best=(-1,0,0)
        a2,b2=A[::2,::2],B[::2,::2]
        for dy in range(-RY,RY+1,2):
            for dx in range(-RX,RX+1,2):
                s=track.score(a2,b2,dx//2,dy//2,y0//2)
                if s>best[0]: best=(s,dx,dy)
        s0,bx,by=best; best=(-1,0,0)
        for dy in range(by-2,by+3):
            for dx in range(bx-2,bx+3):
                s=track.score(A,B,dx,dy,y0)
                if s>best[0]: best=(s,dx,dy)
        s,dx,dy=best; X+=dx;Y+=dy; pos.append((X,Y)); sc.append(s)
    return pos,sc
if __name__=="__main__":
    F=np.load(sys.argv[1]); pos,sc=trk(F)
    np.save(sys.argv[2],np.array([(p[0],p[1],s) for p,s in zip(pos,sc)]))
    print(' '.join(f'{i}:{p[0]},{p[1]},{s:.2f}' for i,(p,s) in enumerate(zip(pos,sc)) if i%10==0 or s<0.7))
