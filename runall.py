#!/usr/bin/env python

import os
import sys

home = '/nethome/acho44/zsim/zSim'

#os.system('./multi_herd_run_wrapper.py --batch_dir BATCH_1117_ii --out_dir_prefix 0 --base_cfg herd_base.cfg --ingress ideal --egress ideal')

os.system('./multi_herd_run_wrapper.py --batch_dir BATCH_1119_md_2ctrl --out_dir_prefix 0 --base_cfg herd_base_DDR.cfg --ingress mem --egress mem --mem_controllers 2')
os.system('killall -9 herd')
os.system('killall -9 nic_proxy_app')
os.system('killall -9 nic_egress_proxy_app')
os.system('ipcrm -a')


os.system('./multi_herd_run_wrapper.py --batch_dir BATCH_1119_md_4ctrl --out_dir_prefix 0 --base_cfg herd_base_DDR.cfg --ingress mem --egress mem --mem_controllers 4')
os.system('killall -9 herd')
os.system('killall -9 nic_proxy_app')
os.system('killall -9 nic_egress_proxy_app')
os.system('ipcrm -a')


os.system('./multi_herd_run_wrapper.py --batch_dir BATCH_1119_md_8ctrl --out_dir_prefix 0 --base_cfg herd_base_DDR.cfg --ingress mem --egress mem --mem_controllers 8')
os.system('killall -9 herd')
os.system('killall -9 nic_proxy_app')
os.system('killall -9 nic_egress_proxy_app')
os.system('ipcrm -a')



os.system('./multi_herd_run_wrapper.py --batch_dir BATCH_1119_md_10ctrl --out_dir_prefix 0 --base_cfg herd_base_DDR.cfg --ingress mem --egress mem --mem_controllers 10')
os.system('killall -9 herd')
os.system('killall -9 nic_proxy_app')
os.system('killall -9 nic_egress_proxy_app')
os.system('ipcrm -a')



os.system('./multi_herd_run_wrapper.py --batch_dir BATCH_1119_md_12ctrl --out_dir_prefix 0 --base_cfg herd_base_DDR.cfg --ingress mem --egress mem --mem_controllers 12')


os.system('killall -9 herd')
os.system('killall -9 nic_proxy_app')
os.system('killall -9 nic_egress_proxy_app')
os.system('ipcrm -a')


