"""sheet.py: one real-game picture per rebuilt stage, for showing"""
import sys;sys.path[:0]=['C:/mvr_2/tools/showcase']
from shoot import run
from PIL import Image,ImageDraw,ImageFont
import concurrent.futures as cf
L='C:/mvr_video/out/levels/';S=[('Futuristic Frenzy',600,None),('Caliente Cavern',420,None),('Emerging Emergency',700,None),('Honeycomb Hustle & Buzzle',0,1240),('A Pane in the Glass',480,None),('The Pit of 100',0,None)]
def one(k):
    n,x,y=S[k];p=L+n+' (recreation).sfmb_map'
    if k==5:p='C:/mvr_video/work/t/pi4.sfmb_map'
    e=dict(MVR_SHOT_TICKS='60',MVR_SHOT_AT='60',MVR_SHOT_INVINCIBLE='1',MVR_SHOT_CAM_X=str(x))
    if y:e['MVR_SHOT_CAM_Y']=str(y)
    g,r=run(p,f'C:/mvr_video/shots/s{k}',e);return g[-1] if g else None
with cf.ThreadPoolExecutor(3) as ex:G=list(ex.map(one,range(6)))
f=ImageFont.truetype('C:/Windows/Fonts/segoeuib.ttf',26);o=Image.new('RGB',(1684,1584),(20,20,28));d=ImageDraw.Draw(o)
for k,g in enumerate(G):
    x,y=k%2*842+5,k//2*526+5
    if g:o.paste(Image.open(g).convert('RGB').resize((832,480),0),(x,y+38))
    d.text((x+4,y),S[k][0],font=f,fill='white')
o.save('C:/mvr_video/work/six_stages.png');print([bool(g) for g in G])
