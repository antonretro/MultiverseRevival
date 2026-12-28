# tr.sh <tag> <enter|-> <until>: traces pr/<tag>-best.txt: tick:x,y
cd /c/mvr_video/work; export SDL_AUDIODRIVER=dummy PATH=/c/mingw64/bin:$PATH; E=(); [ "$2" != - ] && E=(--enter "$2")
timeout 40 ./rs.exe "${LV:-bblite.sfmb_map}" C:/Users/Anthony/Downloads/SFMB-DEMO2.1 C:/mvr_video/dz C:/mvr_2/data/ours --seconds 1 "${E[@]}" --until $3 --from pr/$1-best.txt --check --trace 2>/dev/null > pr/$1.trace
grep '^  at' pr/$1.trace | awk '{printf "%d:%d:%.2f,%.2f\n",NR,$2,$3/16,$4/16}'; grep -E "^FINISHED|finish" pr/$1.trace
