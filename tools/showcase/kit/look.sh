#!/bin/bash
# look.sh <tag> <enter|-> [last ticks]: where the best game of area.py goes (tiles: x,y of the feet)
cd /c/mvr_video/work; export PATH=/c/mingw64/bin:$PATH SDL_AUDIODRIVER=dummy; E=""; [ "$2" != "-" ] && E="--enter $2"
timeout 40 ./rs.exe "$LEVEL" C:/Users/Anthony/Downloads/SFMB-DEMO2.1 C:/mvr_video/dz C:/mvr_2/data/ours --from pr/$1-best.txt --trace --seconds 0 $E $AREA_ARGS 2>/dev/null | grep "^  at" | tail -${3:-240} | awk 'NR%6==0{printf "%.1f,%.1f ",$3/16,$4/16}'; echo
