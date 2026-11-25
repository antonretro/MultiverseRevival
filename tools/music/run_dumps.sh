#!/bin/bash
# run_dumps.sh <rom> <outdir> <game> <boot> <sa1> <songs...>  -- runs dump_spc.lua in batches (test runner dies after ~100 s)
ROM="$1"; OUT="$2"; GAME="$3"; BOOT="$4"; SA1="$5"; shift 5
mkdir -p "$OUT"; : > "$OUT/alllog.txt"
batch=()
run() {
  printf "outdir=%s\ngame=%s\nboot=%s\nsa1=%s\ntimeout=300\nsongs=%s\n" "$OUT" "$GAME" "$BOOT" "$SA1" "${batch[*]}" > /e/mvr_music/tmp/dumpcfg.txt
  (cd /e/mvr_music/mesen && timeout 300 ./Mesen.exe --testrunner "$ROM" "E:/mvr_music/tools/dump_spc.lua" >/dev/null 2>&1; echo "batch ${batch[0]}.. exit $?" >> "$OUT/alllog.txt")
  grep -v "^hb" "$OUT/dumplog.txt" >> "$OUT/alllog.txt"
  batch=()
}
for s in "$@"; do batch+=("$s"); if [ ${#batch[@]} -ge 12 ]; then run; fi; done
[ ${#batch[@]} -gt 0 ] && run
