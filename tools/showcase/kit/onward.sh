#!/bin/bash
# onward.sh <level> <prefix> <via prefix> <seconds> <rounds> <first> <until of area 0> <until of area 1> ...: a whole level, area by area, every area after the real game so far
cd /c/mvr_video/work; lv=$1; pre=$2; vp=$3; sec=$4; rounds=$5; i=$6; shift 6; n=0
for u in "$@"; do if [ $n -ge $i ]; then b=-; [ $n -gt 0 ] && b=pr/$pre$((n-1)).txt; rm -f pr/on-$vp$n-best.txt; ok=0
 for r in $(seq 1 $rounds); do while [ -f /c/Users/Anthony/YouTube/plan/RECORDING.flag ]; do sleep 10; done; python kit/onward.py "$lv" $b $u $sec $vp$n pr/$pre$n.txt ${SEEDS:-3} && ok=1 && break; done
 [ $ok = 1 ] || { echo "stuck at $n"; exit 1; }; fi; n=$((n+1)); done; echo all through
