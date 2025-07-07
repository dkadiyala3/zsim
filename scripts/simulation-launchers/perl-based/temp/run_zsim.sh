#! /bin/bash -v
# Author      : Divya Kiran Kadiyala
# Description : Script to launch zsim runs using perl script.

# Set the following parameters

MAX_PROCS=6
ZSIM_BINARY="/home/mount/zSim/build/opt/zsim"
MASTER_CONFIGS="/home/mount/zSim/scripts/simulation-launchers/perl-based/master-configs"
SCRIPTS_DIR="/home/mount/zSim/scripts"

ENABLE_FIXED_LATENCY="false"

BENCHMARKS="masstree"

ENABLE_CXL="true"
CXL_BW=64 #GB/s
CXL_LATENCIES="50" # PER-DIRECTION Latencies in ns

#TRAFFIC_ALLOC_CONFIGS="weighted-page stateless" # [weighted-page | stateless]
#PERC_CXL_UTILITY="10.0 20.0 25.0 30.0 40.0 50.0 100.0"
#FRAC_CXL_ALLOC="0.05 0.10 0.15 0.20 0.25 0.30 0.35 0.40 0.45 0.50 1.00"

TRAFFIC_ALLOC_CONFIGS="weighted-page" # [weighted-page | stateless]
PERC_CXL_UTILITY="10.0 20.0"
FRAC_CXL_ALLOC="0.15 0.35"

ENABLE_IO="true"
RECV_BUFFER_SIZES="1 2" # 1MB or 2MB
INJECTION_RATES="2 10 16"
CONSUMPTION_RATES="2 10 16"



#RUNCOMMAND="${SCRIPTS_DIR}/run_parallel.pl \

RUNCOMMAND="${SCRIPTS_DIR}/run_zsim_parallel.pl \
--max-procs ${MAX_PROCS} \
--binary ${ZSIM_BINARY} \
--master-configs ${MASTER_CONFIGS} \
--scripts-dir ${SCRIPTS_DIR} \
--enable-fixed-latency ${ENABLE_FIXED_LATENCY} \
--benchmarks ${BENCHMARKS} \
--enable-cxl ${ENABLE_CXL} \
--cxl-bw ${CXL_BW} \
--cxl-latencies ${CXL_LATENCIES} \
--traffic-alloc-configs ${TRAFFIC_ALLOC_CONFIGS} \
--perc-cxl-utility ${PERC_CXL_UTILITY} \
--frac-cxl-alloc ${FRAC_CXL_ALLOC} \
--enable-io ${ENABLE_IO} \
--recv-buffer-sizes ${RECV_BUFFER_SIZES} \
--injection-rates ${INJECTION_RATES} \
--consumption-rates ${CONSUMPTION_RATES}"

echo -e "Launch Command: ${RUNCOMMAND}\n";
/usr/bin/perl ${RUNCOMMAND}

exit;

