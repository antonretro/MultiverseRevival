#!/bin/bash
# T=tag SEEDS="1 2" solo.sh <level file> <area> <seconds> "<via with area 0>": can this one area be crossed? (the area is made the main one)
export PATH=/c/mingw64/bin:$PATH SDL_AUDIODRIVER=dummy; cd /c/mvr_video/work; X=${5:-/c/mvr_video/work/rs.exe}
python - "$1" $2 <<'P'
import sys,msgpack
f,k=sys.argv[1],int(sys.argv[2]);b=open(f,'rb').read();m=msgpack.unpackb(b[b.index(b'|')+1:],strict_map_key=False)
if k:
    S=m['SubStage'][k-1];o=dict(m);o.update({q:v for q,v in S.items() if q!='Name'});m=o
open('C:/mvr_video/work/solo'+sys.argv[2]+'.sfmb_map','wb').write(b"Neoarc's bJson v0.1|"+msgpack.packb(m))
P
for s in ${SEEDS:-1 2}; do timeout $(($3+20)) $X C:/mvr_video/work/solo$2.sfmb_map C:/Users/Anthony/Downloads/SFMB-DEMO2.1 C:/mvr_video/dz C:/mvr_2/data/ours --seconds $3 --seed $s --pull $((s*60)) --via "$4" ${FROM:+--from "$FROM"} 2>/dev/null > pr/solo$T$2-$s.txt & done; wait
for s in ${SEEDS:-1 2}; do grep -E "FINISHED|places" pr/solo$T$2-$s.txt | tail -2 | cut -c1-300; done
