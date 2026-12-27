#!/bin/bash
# prove.sh <tag> <level> <seconds> [more args]: three searches at once; goes on from <tag>N.txt of an earlier call if there is one
export PATH=/c/mingw64/bin:$PATH SDL_AUDIODRIVER=dummy; g="$1"; l="$2"; n="$3"; shift 3; cd /c/mvr_video/work; mkdir -p pr
B=$(ls -t pr/$g-*.txt 2>/dev/null | head -1)
for s in 1 2 3 4; do (f=pr/$g-$s.txt; a=(); [ -f $f ] && cp $f pr/$g-$s.old && a=(--from pr/$g-$s.old); timeout $((n+25)) /c/mvr_sweep/build2/mvr_route_search.exe "$l" C:/Users/Anthony/Downloads/SFMB-DEMO2.1 C:/mvr_video/dz C:/mvr_2/data/ours --seconds $n --seed $((s+RANDOM%900)) --pull $((s*s*30)) "${a[@]}" "$@" 2>/dev/null | grep -v INFO > pr/$g-$s.new; mv pr/$g-$s.new $f) & done; wait
for s in 1 2 3 4; do echo "## $s"; grep -E "FINISHED|replay" pr/$g-$s.txt | cut -c1-150; done
