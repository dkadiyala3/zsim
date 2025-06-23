#! /bin/bash -v
# Author      : Divya Kiran Kadiyala
# Description : Script to launch ASTRASIM runs using perl script.

# Set the following parameters

MAX_PROCS=24
SCRIPTS_DIR="/shared/disaggregated-memory/SCRIPTS"

ASTRASIM_HOME_DIR="/nethome/dkadiyala3/astra-sim-roofline"
MASTER_WORKLOAD_DIR="./master"
MASTER_NETWORK_CONFIG="./master/HGX_H100_Super-Pod_256GPU.json"
MASTER_SYSTEM_CONFIG="./master/HGX_H100_Super-Pod_256GPU.txt"
WORKLOAD_NAME="transformer-1T"

CONFIGS="\
MP128_DP8,\
MP32_DP32"

MEM_BWS="\
1000,\
2000"


RUNCOMMAND="${SCRIPTS_DIR}/run_parallel.pl \
--max-procs=${MAX_PROCS} \
--model-name=${WORKLOAD_NAME} \
--astrahome=${ASTRASIM_HOME_DIR} \
--master-workload-dir=${MASTER_WORKLOAD_DIR} \
--master-network-config=${MASTER_NETWORK_CONFIG} \
--master-system-config=${MASTER_SYSTEM_CONFIG} \
--configs=${CONFIGS} \
--mem-bws=${MEM_BWS}"

echo -e "Launch Command: ${RUNCOMMAND}\n";
/usr/bin/perl ${RUNCOMMAND}

exit;

