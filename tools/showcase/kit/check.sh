#!/bin/bash
# check.sh <proof file> <level file>: does the saved game finish this level file?
export PATH=/c/mingw64/bin:$PATH SDL_AUDIODRIVER=dummy; cd /c/mvr_video/work
timeout 55 /c/mvr_sweep/build2/mvr_route_search.exe "$2" C:/Users/Anthony/Downloads/SFMB-DEMO2.1 "${3:-C:/mvr_video/dz}" C:/mvr_2/data/ours --from "$1" --check 2>/dev/null | grep "finish"
