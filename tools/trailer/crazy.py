from clip import *
import concurrent.futures as cf
def P(t,x,y,**k):return dict(Type=t,X=float(x),Y=float(y),**k)
B=rd('C:/Users/Anthony/Downloads/SFMB-DEMO2.1/Resources/Map/Classic/1-1.sfmb_map');M='C:/Users/Anthony/Downloads/SFMB-DEMO2.1/Resources/Map/'
g=208
def lv(theme,style,en=(),ev=(),**k):
    d=dict(B,GameTheme=style,Theme=theme,**k);d['Enemy']=list(en);d['EventObject']=[e for e in (B.get('EventObject') or [])]+list(ev);return d
HERD=[P(t,430+i*26,g) for i,t in enumerate([3001,3002,3001,3015,3001,3002,3022,3001,3002,3001,3017,3001,3002,3001])]
J=dict(
 mega=(lv('Overworld','SMW',[P([3001,3002,3015,3001,3022,3017][i%6],300+i*30,g) for i in range(26)]),'1-420:RB',dict(MVR_SHOT_FORM='FORM')),
 wind=(lv('Autumn','SMW',[P(3001,420,g),P(3002,520,g)],[P(6038,600,240,Width=75,Height=15,Force=1.6,SubType=1)]),'20-300:R;60-90:RJ;130-165:RBJ;210-240:RBJ',{}),
 bow=(lv('Castle','SMW',[P(3008,330,g)]),'20-60:R;61-90:L;100-130:RJ;150-180:L;200-230:RJ',{}),
 dry=(lv('Castle','NSMBU',[P(3082,330,g)]),'20-60:R;61-90:L;100-130:RJ;150-180:L;200-230:RJ',{}),
 banz=(lv('SkyLand','SMW',[P(3069,470,190),P(3069,640,130),P(3021,420,g,ChainedToStake=False)]),'20-80:R;95-120:LJ;150-180:RBJ;200-260:RB;262-290:RBJ',{}),
)
F={l.split('=')[0]:l.split('=')[1] for l in sys.argv[2:]}
def go(n):
    l,k,e=J[n];return run('cz_'+n,l,k,int(F.get('a',10)),int(F.get('b',300)),dict(e,MVR_SHOT_INVINCIBLE='1',**({'MVR_SHOT_FORM':F.get('form','99')} if 'MVR_SHOT_FORM' in e else {})),step=int(F.get('s',30)))
N=sys.argv[1].split(',')
with cf.ThreadPoolExecutor(3) as ex:R=list(ex.map(go,N))
im=Image.new('RGB',(10*210,len(N)*122))
for j,Q in enumerate(R):
    if Q is not None:
        for i in range(min(10,len(Q))):im.paste(Image.fromarray(Q[i]).resize((208,120)),(i*210,j*122))
im.save(O+'cz.png')
