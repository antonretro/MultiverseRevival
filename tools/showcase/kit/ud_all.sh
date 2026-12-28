# every step of Until Death Do Us Part, in order (udstitch.py needs the video pictures)
cd /c/mvr_video/work/kit; for s in udstitch udart udbones udfix ud; do python $s.py 2>&1 | grep -v Warn; done
