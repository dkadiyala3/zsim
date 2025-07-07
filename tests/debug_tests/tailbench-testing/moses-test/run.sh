#! /bin/bash
./cleanup.sh

ZSIM_BINARY="/home/mount/zSim/AMD-EPYC-9754-baseline/opt/zsim"
cp $ZSIM_BINARY ./

time nice -n 10 ./zsim ./tailbench_trial.cfg > run.log 2>&1
##nice -n -20 ./zsim ./standalone.cfg 2>&1 | tee run.log

perl $ZSIM/scripts/split_zsim_dump.pl ./zsim.out | tee -a run.log
perl $ZSIM/scripts/diff_extract.pl | tee -a run.log
chmod -R 777 *
bzip2 -9 run.log

