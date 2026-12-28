"""hearts.py <level> ...: turns hearts mode on (AbilityFlag bit 0x1000, as in the original) in every area; InitialHP / MaxHP alone do nothing"""
import sys,msgpack
for f in sys.argv[1:]:
    b=open(f,'rb').read();i=b.index(b'|')+1;m=msgpack.unpackb(b[i:],strict_map_key=False)
    for s in [m]+(m.get('SubStage') or []):s['AbilityFlag']=(s.get('AbilityFlag') or 0)|0x1000;s['InitialHP'],s['MaxHP']=3,s.get('MaxHP') or 3
    open(f,'wb').write(b[:i]+msgpack.packb(m));print(f[-60:],m['AbilityFlag'])
