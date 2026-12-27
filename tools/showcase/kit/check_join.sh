#!/bin/bash
# check_join.sh <level file> <joined keys file>: does the joined game finish the whole level?
cd /c/mvr_video/work; PATH=/c/mingw64/bin:$PATH SDL_AUDIODRIVER=dummy timeout 55 ./rs.exe "$1" C:/Users/Anthony/Downloads/SFMB-DEMO2.1 C:/mvr_video/dz C:/mvr_2/data/ours --from "$2" --check 2>/dev/null | tail -2
