#!/bin/bash
# trace.sh <tag> <level name>: where the best game so far goes (stage:x,y keys/point)
export PATH=/c/mingw64/bin:$PATH SDL_AUDIODRIVER=dummy; cd /c/mvr_video/work; cp pr/mmx-1.txt pr/mm.tr
timeout 50 /c/mvr_sweep/build2/mvr_route_search.exe "C:/mvr_video/out/levels/$2 (recreation).sfmb_map" C:/Users/Anthony/Downloads/SFMB-DEMO2.1 C:/mvr_video/dz C:/mvr_2/data/ours --seconds 1 --seed 5 --from pr/$1.tr --via "$(cat kit/$1.via)" --trace 2>/dev/null | grep "^  at" | awk '{a[NR]=$2":"int($3/16)","int($4/16)" "$6"/"$8} END{for(i=1;i<=NR;i+=int(NR/70)+1)printf "%s | ",a[i];print "";for(i=(NR>60?NR-60:1);i<=NR;i+=4)printf "%s | ",a[i];print NR}'
