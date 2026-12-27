"""part.py <level> <tag> <area 0..4> <x> <y> <via>: one area as a level of its own, starting at that place, for the finish search"""
import sys,msgpack
L,tag,k,x,y,via=sys.argv[1:7];k=int(k);h,b=open(L,'rb').read().split(b'|',1);m=msgpack.unpackb(b,raw=False);S=[m]+(m.get('SubStage') or []);j=dict(S[k])
for q in('Texture','CustomEnemyTemplate','Title','Creator','GameTheme','Version','Time'):j[q]=m.get(q)
j['SubStage']=S[k+1:] or None;j['MapObject']=[o for o in j.get('MapObject') or [] if o['Type']!=1003]+[dict(Type=1003,X=int(x),Y=int(y))]
if len(sys.argv)>7:                                            # items to start with, on him: 2022 the leaf
    w=j['MaxPage']*16;j['Item']=(j.get('Item') or [])+[dict(Type=int(q),Index=(int(y)-n)*w+int(x)) for n,q in enumerate(sys.argv[7].split(','))]
open(f"C:/mvr_video/out/levels/{tag} (recreation).sfmb_map",'wb').write(h+b'|'+msgpack.packb(j,use_bin_type=True));open(f'kit/{tag}.via','w').write(via)
