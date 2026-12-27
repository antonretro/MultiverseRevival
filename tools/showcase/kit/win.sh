# win.sh <level> <via tag> <sec> <seeds>: search a whole old level, print each result
cd /c/mvr_video/work; export PATH=/c/mingw64/bin:$PATH SDL_AUDIODRIVER=dummy
for s in $4; do timeout $(($3+25)) ./rs.exe $1 C:/Users/Anthony/Downloads/SFMB-DEMO2.1 C:/mvr_video/dz C:/mvr_2/data/ours --seconds $3 --seed $s --via "$(cat kit/$2.via)" --until -1 2>/dev/null > pr/$2-$s.txt & done; wait
for s in $4; do grep "FINISHED" pr/$2-$s.txt | cut -c1-140; done
