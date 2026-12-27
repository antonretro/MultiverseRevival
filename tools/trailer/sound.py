"""the sound of the trailer: Sunset, a few of the game's own sounds, then the Wonder song"""
import numpy as np,subprocess,sys
from trailer import P,BAR,K,O,fr
from scipy.signal import butter,sosfilt
SR=48000;SD='C:/Users/Anthony/Downloads/SFMB-DEMO2.1/Resources/Sound/'
def rd(f,ss=0):
    b=subprocess.run(['ffmpeg','-v','error','-ss',str(ss),'-i',f,'-f','f32le','-ac','2','-ar',str(SR),'-'],capture_output=True).stdout;return np.frombuffer(b,np.float32).reshape(-1,2).copy()
T=lambda b:int(fr(b)/60*SR)
L=T(P[-1][1]);X=np.zeros((L,2),np.float32)
def rms(a):return float(np.sqrt((a**2).mean())+1e-9)
m=rd(O+'sunset.wav');m*=.13/rms(m);a0=int((K*BAR-.029)*SR);M=m[a0:a0+T(35)].copy()
lo=sosfilt(butter(4,420,'low',fs=SR,output='sos'),M,axis=0).astype(np.float32)*.9;t3=T(3);t=np.arange(len(M))/SR;w=np.clip((t-(t3/SR-.02))/.02,0,1)[:,None].astype(np.float32);M=lo*(1-w)+M*w
f=np.clip(t/1.2,0,1)[:,None].astype(np.float32);M*=f;M[t3-int(.23*SR):t3]*=np.linspace(1,.0,int(.23*SR),dtype=np.float32)[:,None]
o=int(1.7*SR);M[-o:]*=np.linspace(1,0,o,dtype=np.float32)[:,None]**1.3;X[:len(M)]+=M
def fx(n,b,g=.12,late=0.):
    s=rd(SD+n+'.wav');k=np.abs(s).max()+1e-9;s*=g*3/k;i=T(b)+int(late*SR);s=s[:max(0,L-i)];X[i:i+len(s)]+=s
Q=.25
fx('PowerUp',3,.11);fx('Coin',1.25,.05)
fx('PowerUpMega',11,.10);[fx('BreakBlock',11,.07,late=v) for v in(.45,1.0,1.7)]
fx('CannonBig',12.5,.14);fx('BowserFire',13.5,.13);fx('Kicked',14.5,.08,late=.55);fx('Wind',15.5,.10)
for i in range(16):fx('MenuTak',18,.05,late=i*(2*BAR-.4)/17)
fx('MarioLetsGo',20,.12);fx('BigCoin',21.75,.08);fx('Wind',22.05,.07);[fx('MenuTak',22.5+.5*i,.05) for i in range(10)];fx('BigCoin',27.5,.08)
for i in range(8):fx('Coin',29,.055,late=i*BAR/4*.92)
fx('PowerUp',31.25,.08);fx('1UP',32.25,.10)
z=rd('C:/mvr_video/tr/SMBWOverworld.wav');z*=.10/rms(z);i=T(35)+int(.8*SR);n=L-i;Z=z[:n].copy();u=np.arange(n)/SR;Z*=(np.clip(u/.5,0,1)*np.clip((n/SR-u)/1.6,0,1))[:,None].astype(np.float32);X[i:i+n]+=Z
print('peak before',np.abs(X).max());X=np.tanh(X*1.15)/1.15
p=subprocess.run(['ffmpeg','-v','error','-y','-f','f32le','-ar',str(SR),'-ac','2','-i','-','-af','loudnorm=I=-14:TP=-1.2:LRA=11','-ar',str(SR),O+'trailer.wav'],input=X.astype(np.float32).tobytes());print('sound',L/SR,'s')
