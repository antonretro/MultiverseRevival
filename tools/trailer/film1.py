from clip import *
import concurrent.futures as cf
L='C:/mvr_video/out/levels/'
J={'ccA':('Caliente Cavern (recreation)','pr/cc-2.txt',150,510),'eeA':('Emerging Emergency (recreation)','pr/ee-2.txt',300,660),'piA':('The Pit of 100 (recreation)','pr/pi-1.txt',200,560),'fuA':('Futuristic Frenzy (recreation)','pr/fu-3.txt',200,560),'hoA':('Honeycomb Hustle & Buzzle (recreation)','pr/ho-3.txt',900,1260),'paA':('A Pane in the Glass (recreation)','pr/pa-3.txt',300,660)}
def go(k):l,p,a,b=J[k];film(k,L+l+'.sfmb_map',keys(p),a,b)
with cf.ThreadPoolExecutor(2) as ex:list(ex.map(go,sys.argv[1:] or J))
