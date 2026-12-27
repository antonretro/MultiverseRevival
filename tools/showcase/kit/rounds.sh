#!/bin/bash
# rounds.sh <tag> <enter|-> <until> <rounds> [seeds]   (LEVEL = the level file): area.py again and again until it wins
cd /c/mvr_video/work
for r in $(seq 1 $4); do timeout 110 python kit/area.py "$1" "$LEVEL" "$2" "$3" 45 ${5:-1}; [ -f pr/$1-win.txt ] && break; done
