#! /bin/bash
./cleanup.sh
time $ZSIM/build/opt/zsim ./standalone.cfg 2>&1 | tee run.log 
#time $ZSIM/temp/opt/zsim ./standalone.cfg 2>&1 | tee run.log
perl $ZSIM/scripts/split_zsim_dump.pl ./zsim.out
perl diff_extract.pl
chmod -R 777 *

