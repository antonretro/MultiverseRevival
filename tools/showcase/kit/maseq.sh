# maseq.sh <level> "<legs>" <saved game before> : Mirrored Mansion leg by leg
declare -A U=([a]=1 [b]=2 [c]=3 [d]=2 [e]=3 [f]=4 [g]=1 [h]=0 [i]=-1); prev=${3:-'-'}
cd /c/mvr_video/work
for l in $2; do ok=1
 for r in $(seq 1 ${ROUNDS:-20}); do [ -f /c/Users/Anthony/YouTube/plan/RECORDING.flag ] && exit 1
  MVR_MORE="C:/Users/Anthony/Downloads/Multiverse Revival/Data/v7.25" SLOW=${SLOW:-0} python kit/onward.py $1 $prev ${U[$l]} ${SEC:-14} ma$l pr/ma$l.txt ${SEEDS:-3} 2>/dev/null && ok=0 && break; done
 [ $ok = 1 ] && { echo stuck $l; exit 1; }; prev=pr/ma$l.txt; done
