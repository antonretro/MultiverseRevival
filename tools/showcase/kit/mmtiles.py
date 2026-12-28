"""mmtiles.py <map.npz> <tile sheet> <out.npz>: which of the style's own tiles every cell is, whatever its brightness (best gain, then what is left over)"""
import sys,numpy as np
from PIL import Image
OX=2
def match(M,sheet,ox=OX,bg=None):
    T=np.asarray(Image.open(sheet).convert('RGBA')).astype(np.float32);R,Cc=T.shape[0]//16,T.shape[1]//16;I=[];B=[];A=[]
    for i in range(R*Cc):
        t=T[i//Cc*16:i//Cc*16+16,i%Cc*16:i%Cc*16+16];m=t[...,3]>127
        if m.mean()>=.25:I.append(i);B.append((t[...,:3]*m[...,None]).ravel());A.append(np.repeat(m.ravel(),3))
    B=np.array(B);A=np.array(A).astype(np.float32);H,W=M.shape[0]//16,(M.shape[1]-ox)//16;c=np.stack([M[y*16:y*16+16,ox+x*16:ox+x*16+16].ravel() for y in range(H) for x in range(W)])
    tt=(B*B).sum(1);ct=c@B.T;g=ct/tt;cc=(c*c)@A.T;e=np.sqrt(np.maximum(cc-ct*ct/tt,0)/np.maximum(cc,1));full=A.mean(1);e=e+(1-full)*.12+(g>1.25)*1. ;k=e.argmin(1);o=np.sort(e,1)
    return np.array(I)[k].reshape(H,W),g[np.arange(len(k)),k].reshape(H,W),e.min(1).reshape(H,W),(o[:,1]-o[:,0]).reshape(H,W)
def draw(I,G,E,sheet,lim=.35,bright=True):
    T=Image.open(sheet).convert('RGBA');C=T.width//16;o=Image.new('RGBA',(I.shape[1]*16,I.shape[0]*16),(40,40,70,255))
    for y,x in np.ndindex(I.shape):
        if E[y,x]<lim:i=int(I[y,x]);t=T.crop((i%C*16,i//C*16,i%C*16+16,i//C*16+16));o.paste(t,(x*16,y*16),t)
    return o.convert('RGB')
if __name__=='__main__':
    z=np.load(sys.argv[1]);I,G,E,D=match(z['M'],sys.argv[2]);np.savez(sys.argv[3],I=I,G=G,E=E,D=D);draw(I,G,E,sys.argv[2]).save(sys.argv[3][:-3]+'png');print(sys.argv[3],I.shape,'left over: median %.2f, under .35: %d%%'%(np.median(E),100*(E<.35).mean()))
