#! /bin/bash

./cleanup.sh

ZSIM_BINARY="/home/mount/zSim/build/opt/zsim"
SCRIPTS_DIR="/home/mount/zSim/scripts/simulation-launchers/perl-based/master-configs"

{ time nice -n 10 "$ZSIM_BINARY" ./zsim.cfg; } > run.log 2>&1

perl ${SCRIPTS_DIR}/split_zsim_dump.pl ./zsim.out 2>&1 | tee -a run.log
perl ${SCRIPTS_DIR}/diff_extract.pl 2>&1 | tee -a run.log
chmod -R 777 *
bzip2 -9 run.log

