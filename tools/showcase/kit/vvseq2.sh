# vvseq.sh <level> <first leg letter> <out prefix> : Ventilation Venture leg by leg; UNT = the area each leg ends in
declare -A U=([a]=1 [b]=0 [c]=1 [d]=0 [e]=1 [f]=0 [g]=1 [h]=1 [i]=0 [j]=4 [k]=2 [l]=3 [m]=2 [n]=3 [o]=2 [p]=3 [q]=3 [r]=2 [s]=3 [t]=2 [u]=4 [v]=-1)
prev=${3:-'-'}
for l in $2; do ok=1
 for r in $(seq 1 ${ROUNDS:-20}); do [ -f /c/Users/Anthony/YouTube/plan/RECORDING.flag ] && exit 1
  MVR_MORE="C:/Users/Anthony/Downloads/Multiverse Revival/Data/v7.25" SLOW=1 python kit/onward.py $1 $prev ${U[$l]} ${SEC:-16} vv$l pr/v$l.txt 2 2>/dev/null && ok=0 && break; done
 [ $ok = 1 ] && exit 1; prev=pr/v$l.txt; done
