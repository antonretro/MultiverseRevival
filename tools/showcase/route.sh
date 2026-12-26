#!/bin/bash
# route.sh <level> [seconds] [more args]: three searches at once
export PATH=/c/mingw64/bin:$PATH SDL_AUDIODRIVER=dummy; l="$1"; n=${2:-90}; shift 2
for s in 1 2 3; do (timeout $((n+15)) /c/mvr_sweep/build2/mvr_route_search.exe "$l" C:/Users/Anthony/Downloads/SFMB-DEMO2.1 C:/mvr_video/dz C:/mvr_2/data/ours --seconds $n --seed $s --pull $((s*s*30)) "$@" 2>/dev/null > rs$s.txt) & done; wait
for s in 1 2 3; do echo "## $s"; grep -v INFO rs$s.txt | tail -3 | cut -c1-1500; done
