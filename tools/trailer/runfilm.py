"""runfilm.py <tags>: films the kept game of runs.json, every frame, clean picture -> v_<tag>.mkv + .pos, and a sheet"""
import sys,json,os,concurrent.futures as cf,re,subprocess
sys.path[:0]=['C:/mvr_video/tr','C:/mvr_video/work'];import clip,wallfilm as wf;from mix import T,f
from PIL import Image,ImageDraw
clip.EXE='C:/mvr_video/work/mvr_new3.exe';clip.D=wf.D;R=json.load(open('C:/mvr_video/tr/runs.json'));O='C:/mvr_video/tr/'
def go(t):
    clip.film('v_'+t,f(T[t]),R[t]['keys'],1,R[t]['alive'],dict(MVR_SHOT_POS='1'))
    L=[l for l in open(O+f'v_{t}.pos')];subprocess.run(['ffmpeg','-v','error','-y','-i',O+f'v_{t}.mkv','-vf','select=not(mod(n\\,30)),scale=240:-1:flags=neighbor,tile=8x2','-frames:v','1','-update','1',O+f'vs_{t}.png']);print(t,len(L),flush=True)
with cf.ThreadPoolExecutor(2) as ex:list(ex.map(go,sys.argv[1:] or R))
