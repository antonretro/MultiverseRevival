# try.sh <keys file> <script> <out>: play a script by hand after a saved game
cd /c/mvr_video/work; export PATH=/c/mingw64/bin:$PATH SDL_AUDIODRIVER=dummy
timeout 50 ./rs.exe ${LEVEL:-lite_sh.sfmb_map} C:/Users/Anthony/Downloads/SFMB-DEMO2.1 C:/mvr_video/dz C:/mvr_2/data/ours --from $1 --script $2 2>/dev/null > $3; grep -v "^keys [0-9]*-\|^goes" $3
