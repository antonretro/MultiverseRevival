# try.sh <level> <before> <plan like _50,R30> <out> : plays a plan after a saved game and writes its trace (rs2)
cd /c/mvr_video/work; export PATH=/c/mingw64/bin:$PATH SDL_AUDIODRIVER=dummy
python - "$3" "$4" <<'P'
import re,sys
k=[];t=1
for q in sys.argv[1].split(','):
    c,m=re.match(r'([A-Z]+|_)(\d+)$',q).groups();m=int(m)
    if c!='_':k.append((t,t+m-1,c))
    t+=m
k.append((t,t,'S'))
open(sys.argv[2]+'.tr','w').write('NOT FINISHED in 1 s: 1 games, farthest 0\nkeys '+';'.join(f'{a}-{b}:{c}' for a,b,c in k)+'\n')
P
timeout 50 ./rs3.exe "$1" C:/Users/Anthony/Downloads/SFMB-DEMO2.1 C:/mvr_video/dz "C:/Users/Anthony/Downloads/Multiverse Revival/Data/v7.25" C:/mvr_2/data/ours --before "$2" --seconds 0 --until -1 --from $4.tr --trace 2>/dev/null > $4.trace; grep -c "^  at" $4.trace; grep -v "^  at" $4.trace | tail -2 | cut -c1-160
