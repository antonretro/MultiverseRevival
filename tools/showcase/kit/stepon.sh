# stepon.sh <n> <plan>: the approach to the red field with another step -> pr/so<n>.tr + .trace, then riseplan
cd /c/mvr_video/work; export PATH=/c/mingw64/bin:$PATH SDL_AUDIODRIVER=dummy
python - $1 $2 <<'P'
import re,sys
n,plan=sys.argv[1:3];K=[(int(a),int(b),c) for a,b,c in re.findall(r'(\d+)-(\d+):(\w+)',re.search(r'^keys (.*)$',open('C:/mvr_video/work/pr/ge.tr').read(),re.M)[1])];T=2712;k=[(a,min(b,T),c) for a,b,c in K if a<=T];t=T+1
for q in plan.split(','):
    c,m=re.match(r'([A-Z]+|_)(\d+)$',q).groups();m=int(m)
    if c!='_':k.append((t,t+m-1,c))
    t+=m
open(f'C:/mvr_video/work/pr/so{n}.tr','w').write('NOT FINISHED in 1 s: 1 games, farthest 67000\nkeys '+';'.join(f'{a}-{b}:{c}' for a,b,c in k)+'\n')
P
timeout 40 ./rs2.exe "../out/levels/Gravity Insanity (recreation).sfmb_map" C:/Users/Anthony/Downloads/SFMB-DEMO2.1 C:/mvr_video/dz C:/mvr_2/data/ours --before pr/g3.txt --seconds 0 --from pr/so$1.tr --via "$(paste -sd';' kit/gi4.via)" --trace 2>/dev/null | grep "^  at" > pr/so$1.trace
echo "== $1 $2"; RUN=pr/so$1.tr OUTF=pr/fs$1.txt MG=${MG:-1} timeout 45 python kit/riseplan.py 2>&1 | tail -4
