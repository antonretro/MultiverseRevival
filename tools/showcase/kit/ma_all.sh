# every step of Mirrored Mansion after the stitching, in order
cd /c/mvr_video/work/kit; for s in mafix masky mabrk ma; do python $s.py 2>&1 | grep -v Warn; done
