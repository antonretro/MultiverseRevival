# after a rebuild: new tool, tests, does the saved game of area one still play the same
cp /c/mvr_sweep/build2/mvr_route_search.exe /c/mvr_video/work/rs.exe; cd /c/mvr_sweep; PYTHONIOENCODING=utf-8 python runtests2.py 2 "b6_small|batch3_tests" | tail -1; grep -h "FAIL\|onut" results/mvr_b6_small_tests.txt results/mvr_batch3_tests.txt
cd /c/mvr_video/work; printf 'keys 0 1\n' > pr/s0.txt; bash kit/try.sh pr/sh0-win.txt pr/s0.txt pr/s0.out
