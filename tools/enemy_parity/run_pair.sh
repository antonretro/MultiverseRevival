#!/bin/bash
# run_pair.sh <name> <scenario> <enemy types...>  : level -> original grab (14 s) + Revival shots (every 3 ticks, 840 ticks)
# env: REV_EXE (default the ship build), SECS, TICKS, SKIP
name=$1; scen=$2; shift 2
R=/c/mvr/b55-enemies; DEMO=/e/mvr_c/b55-enemies-orig/demo; OUT=/e/mvr_c/b55-enemies-shots/$name
EXE=${REV_EXE:-/c/mvr/ship/build/MultiverseRevival.exe}
python -I $R/tools/enemy_parity/mk_level.py $scen $DEMO/Resources/Map/mvr_test_$name.sfmb_map "$@" || exit 1
rm -rf $OUT; mkdir -p $OUT/orig $OUT/rev
python -I $R/tools/enemy_parity/grab_orig.py $DEMO mvr_test_$name.sfmb_map $OUT/orig --secs ${SECS:-14} --fps 40 --skip ${SKIP:-3} ${GRABARGS}
T=${TICKS:-840}
AT=$(python -c "print(','.join(str(i) for i in range(1,$T+1,3)))")
cd $(dirname $EXE) && MVR_SHOT_LEVEL="$DEMO/Resources/Map/mvr_test_$name.sfmb_map" MVR_SHOT_TICKS=$T MVR_SHOT_AT=$AT ${REVENV} timeout 600 $EXE "C:/Users/Anthony/Downloads/SFMB-DEMO2.1" --snapshot "$OUT/rev" >/dev/null 2>&1
for d in orig rev; do python -I $R/tools/enemy_parity/track.py $OUT/$d > $OUT/$d.txt; done
echo done $OUT
