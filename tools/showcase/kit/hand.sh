# hand.sh <level> <start game> <name> <script>: play by hand, short report
printf "$4" > pr/h$3.txt; LEVEL=$1 bash /c/mvr_video/work/kit/try.sh $2 pr/h$3.txt pr/h$3.out | sed 's/ blocks//; s/form 0 //; s/coins 0//; s/\[RisingWisp 79.0,27.0\]//' | cut -c1-170 | sed "s/^/$3: /"
