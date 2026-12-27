"""lite.py <level file> <out>: the same level without its pictures, for the finish search (rooms reload many times faster). Check the win on the real file."""
import sys,msgpack
b=open(sys.argv[1],'rb').read();i=b.index(b'|')+1;m=msgpack.unpackb(b[i:],strict_map_key=False)
for a in [m]+(m.get('SubStage') or []):
    a['Texture']=None;a['EventObject']=[o for o in a.get('EventObject') or [] if o['Type']!=6040] or None
open(sys.argv[2],'wb').write(b[:i]+msgpack.packb(m))
