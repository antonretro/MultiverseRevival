"""black.py <level>: cells of a stage's scenery that are plain black (never seen in the video)"""
import sys,msgpack,base64,zlib,numpy as np
sys.path[:0]=['C:/mvr_video/work/kit','C:/mvr_2/tools/showcase']
from crisp import unpack
m=msgpack.unpackb(open(sys.argv[1],'rb').read().split(b'|',1)[1],raw=False);T={t['ID']:t for t in m.get('Texture') or []}
for si,s in enumerate([m]+(m.get('SubStage') or [])):
    bad=set()
    for e in s.get('EventObject') or []:
        if e.get('Type')!=6040 or e.get('PixelArtID') not in T:continue
        a=unpack(T[e['PixelArtID']]);h,w=a.shape[:2];x0,y0=e['X']-w/2,e['Y']-h
        for y in range(0,h-15,16):
            for x in range(0,w-15,16):
                c=a[y:y+16,x:x+16]
                if (c[...,3]>0).all() and c[...,:3].max()<12:bad.add((int((x0+x)//16),int((y0+y)//16)))
    print(si,s.get('Theme'),len(bad),sorted(bad)[:60])
