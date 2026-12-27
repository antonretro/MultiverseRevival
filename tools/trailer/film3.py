import sys;sys.argv=['x','none']
exec(open('crazy.py').read().split('F={l.split')[0])
L='C:/mvr_video/out/levels/';R=' (recreation)';V=dict(MVR_SHOT_INVINCIBLE='1')
A=[('c_mega','mega',60,260,dict(V,MVR_SHOT_FORM='13')),('c_wind','wind',60,210,V),('c_banz','banz',110,260,V),('c_bow','bow',90,240,V),('c_dry','dry',90,240,V),
('ccA','Caliente Cavern','pr/cc-2.txt',270,420),('eeA','Emerging Emergency','pr/ee-2.txt',360,510),('hoA','Honeycomb Hustle & Buzzle','pr/ho-3.txt',900,1050),('paA','A Pane in the Glass','pr/pa-3.txt',390,540),('fuA','Futuristic Frenzy','pr/fu-3.txt',330,480),('piA','The Pit of 100','pr/pi-1.txt',200,350)]
def go(j):
    try:
        if j[0][:2]=='c_':film(j[0],J[j[1]][0],J[j[1]][1],j[2],j[3],j[4])
        else:film(j[0],L+j[1]+R+'.sfmb_map',keys(j[2]),j[3],j[4])
    except Exception as e:print(j[0],'ERROR',str(e)[-200:])
with cf.ThreadPoolExecutor(2) as ex:list(ex.map(go,A))
