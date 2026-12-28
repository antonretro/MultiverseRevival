# ecseq.sh <level> "<legs>" <saved game before> : Entangled Citadel leg by leg
declare -A U=([a]=1 [b]=2 [c]=3 [d]=4 [e]=3 [f]=-1); prev=${3:-'-'}
for l in $2; do ok=1
 for r in $(seq 1 ${ROUNDS:-20}); do [ -f /c/Users/Anthony/YouTube/plan/RECORDING.flag ] && exit 1
  MVR_MORE="C:/Users/Anthony/Downloads/Multiverse Revival/Data/v7.25" SLOW=${SLOW:-0} python kit/onward.py $1 $prev ${U[$l]} ${SEC:-16} ec$l pr/ec$l.txt ${SEEDS:-1} 2>/dev/null && ok=0 && break; done
 [ $ok = 1 ] && exit 1; prev=pr/ec$l.txt; done
