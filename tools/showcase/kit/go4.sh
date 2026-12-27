#!/bin/bash
# go.sh <tag> <level name> <seconds>: prove.sh with the stage's way points, and what came out
cd /c/mvr_video/work; a=(); [ -f kit/$1.via ] && a=(--via "$(cat kit/$1.via)"); bash kit/prove4.sh $1 "C:/mvr_video/out/levels/$2 (recreation).sfmb_map" $3 "${a[@]}" >/dev/null; for i in 1 2 3 4; do echo "$1-$i $(grep -E 'FINISHED|replay|repeat' pr/$1-$i.txt | cut -c1-120 | tr '\n' '|')"; done
