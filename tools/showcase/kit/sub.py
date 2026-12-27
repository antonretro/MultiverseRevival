"""sub.py <level> <area number> <camx,..> [camy] [tick]: pictures of one of the level's areas (that area made the main one)"""
import sys,msgpack,subprocess
f,k=sys.argv[1],int(sys.argv[2]);b=open(f,'rb').read();m=msgpack.unpackb(b[b.index(b'|')+1:],strict_map_key=False)
if k:
    S=m['SubStage'][k-1];o=dict(m);o.update({q:v for q,v in S.items() if q!='Name'});o['SubStage']=None;m=o
p='C:/mvr_video/work/sub.sfmb_map';open(p,'wb').write(b"Neoarc's bJson v0.1|"+msgpack.packb(m))
subprocess.run([sys.executable,'C:/mvr_video/work/kit/shots.py',p,sys.argv[3],sys.argv[5] if len(sys.argv)>5 else '100']+([sys.argv[4]] if len(sys.argv)>4 and sys.argv[4]!='-' else []))
