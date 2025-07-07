#! /bin/bash
./cleanup.sh
nice -n -20 $ZSIM/build/opt/zsim ./indp_nw_config_test.cfg 2>&1 | tee run.log 
#time $ZSIM/build/opt/zsim ./standalone.cfg 2>&1 | tee run.log 
#time $ZSIM/build/opt/zsim ./standalone.cfg > run.log 2>&1
perl $ZSIM/scripts/split_zsim_dump.pl ./zsim.out
perl $ZSIM/scripts/diff_extract.pl
chmod -R 777 *

