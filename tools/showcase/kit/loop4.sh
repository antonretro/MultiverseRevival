#!/bin/bash
# loop.sh <tag> <level name> <rounds> <seconds>: the finish search round after round; every round goes on from the best game so far
cd /c/mvr_video/work; for r in $(seq $3); do bash kit/go4.sh $1 "$2" $4; grep -l "^FINISHED" pr/$1-?.txt && break
  b=$(for i in 1 2 3 4; do echo "$(grep -o 'farthest [0-9-]*' pr/$1-$i.txt | cut -d' ' -f2) $i"; done | sort -rn | head -1 | cut -d' ' -f2); for i in 1 2 3 4; do [ $i != "$b" ] && cp pr/$1-$b.txt pr/$1-$i.txt; done; done; echo done
