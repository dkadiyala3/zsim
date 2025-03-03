#! /bin/bash

FILES=" \
zsim.h5 \
zsim-ev.h5 \
zsim-cmp.h5 \
zsim.out out.cfg \
heartbeat \
lg_clk_slack.txt \
IRSR_dump.csv \
cq_sizes_all_cores.txt \
timestamps_core_*.txt \
timestamps_nic_core_*.txt \
memory_controller_*_bandwidth.txt \
mem-*_used_memory_bandwidth.txt \
nic_egress_bandwidth.txt \
nic_ingress_bandwidth.txt \
run_success \
latency_hist.txt \
dramsim.log \
dramsim.*.log \
pin.log \
.*.*.sw* \
*.csv \
*.json \
*.json.bz2 \
zsim.out \
zsim.out.* \
results \
*epoch.json \
run.log \
procs.ext \
*.histogram \
*.cdf \
*.summary \
*.raw \
"

echo -e "Removing the files ${FILES}\n"		
rm -rf ${FILES}
