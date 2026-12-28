# leg.sh <level> <before|-> <until> <tag> [seeds] [rounds]: keep searching one leg from its best game
cd /c/mvr_video/work; export MVR_MORE="C:/Users/Anthony/Downloads/Multiverse Revival/Data/v7.25" KEEP=1 SLOW=${SLOW:-2}
for r in $(seq 1 ${6:-15}); do [ -f /c/Users/Anthony/YouTube/plan/RECORDING.flag ] && exit 1; python kit/onward.py $1 $2 $3 ${SEC:-18} $4 pr/$4.txt ${5:-1} 2>/dev/null && exit 0; done; echo stuck $4; exit 1
