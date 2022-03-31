#!/usr/bin/env python

import os
import sys
import argparse

#args: 1 outdir 2 zsim_exec 3 base cfg file 4 num_server 5 phaseLength 
#      6 packet_injection_rate 7 packet_count 8 update fraction
#this script assumes process 2 will have herd and its params in the base cfg file

# this is your base zsim directory
home = '/nethome/mvemmou3/zSim'
herd_path = '/nethome/mvemmou3/herd-sonuma-zsim'

# parse cmd args
parser = argparse.ArgumentParser()
parser.add_argument('--out_dir', type=str, default='out_dir')
parser.add_argument('--exec_file', type=str, default='build/opt/zsim')
parser.add_argument('--base_cfg', type=str, default='herd_base.cfg')
parser.add_argument('--herd_exec', type=str, default='build/herd')

parser.add_argument('--send_in_loop', type=str, default='false')
parser.add_argument('--num_server', type=str, default='18')
parser.add_argument('--num_keys', type=str, default='8192')
parser.add_argument('--phaseLength', type=str, default='1000')
parser.add_argument('--packet_injection_rate', type=str, default='10')
parser.add_argument('--packet_count', type=str, default='1000000')
parser.add_argument('--update_fraction', type=str, default='100')
parser.add_argument('--pp_policy', type=str, default='2')
parser.add_argument('--ingress', type=str, default='ideal')
parser.add_argument('--egress', type=str, default='ideal')
parser.add_argument('--mem_controllers', type=str, default='6')
parser.add_argument('--ddio_ways',type=int, default=0)
parser.add_argument('--load_dist',type=str, default='0')
parser.add_argument('--load_balance',type=str, default='0')
parser.add_argument('--arrival_dist',type=str, default='0')
parser.add_argument('--non_net_cores',type=str,default='0')
parser.add_argument('--no_bw', type=str, default='false')
parser.add_argument('--no_latency', type=str, default='false')
parser.add_argument('--recv_buf_pool_size', type=str, default='524288')
parser.add_argument('--request_size', type=str, default='512')
args = parser.parse_args()



# 1st input: the output directory you want the run to take place + store results
#outdir = sys.argv[1] 
outdir = args.out_dir
os.system('rm -rf '+outdir)
os.system('mkdir '+outdir)
os.chdir(outdir)


# 2nd input: the zsim executable to use
#zsim_exec = sys.argv[2]
zsim_exec = args.exec_file
os.system ('cp '+home+'/'+zsim_exec+' .')

# 3rd input: the base config file (assuming it's in the tests folder)
#confile = sys.argv[3]
confile = args.base_cfg
os.system('cp '+home+'/tests/'+confile+' .')

#### copy executables known to be needed
os.system('cp '+home+'/tests/nic_proxy_app .')
os.system('cp '+home+'/tests/nic_egress_proxy_app .')

herd_exec = args.herd_exec
os.system('cp '+herd_path+'/'+herd_exec+' .')

# configurable param input:
num_server = args.num_server
phaseLength = args.phaseLength
packet_injection_rate = args.packet_injection_rate
packet_count = args.packet_count
update_fraction = args.update_fraction
pp_policy = args.pp_policy
ingr = args.ingress
egr = args.egress
send_in_loop = args.send_in_loop
num_keys=args.num_keys
mem_controllers=args.mem_controllers
ddio_ways = args.ddio_ways
load_dist = args.load_dist
arrival_dist = args.arrival_dist
load_balance = args.load_balance
non_net_cores = args.non_net_cores
no_bw = args.no_bw
no_latency = args.no_latency
recv_buf_pool_size = args.recv_buf_pool_size
request_size = args.request_size


# create params.txt in outdir to record input params to this run/dir
fpar = open('params.txt', 'w')
fpar.write('num_server ='+num_server+'\n')
fpar.write('phaseLength ='+phaseLength+'\n')
fpar.write('packet_injection_rate ='+packet_injection_rate+'\n')
fpar.write('packet_count ='+packet_count+'\n')
fpar.close()


# create the new config file
f1 = open(confile)
f2 = open('conf.cfg','w')
line = f1.readline()
while line:
	if 'num_server' in line:
		tmp = line.split('=')[0]
		f2.write(tmp+'= '+num_server+';\n')
	elif 'phaseLength' in line:
		tmp = line.split('=')[0]
		f2.write(tmp+'= '+phaseLength+';\n')
	elif 'packet_injection_rate' in line:
		tmp = line.split('=')[0]
		f2.write(tmp+'= '+packet_injection_rate+';\n')
	elif 'packet_count' in line:
		tmp = line.split('=')[0]
		f2.write(tmp+'= '+packet_count+';\n')
	elif 'update_fraction' in line:
		tmp = line.split('=')[0]
		f2.write(tmp+'= '+update_fraction+';\n')
	elif 'pp_policy' in line:
		tmp = line.split('=')[0]
		f2.write(tmp+'= '+pp_policy+';\n')
	elif 'ingress' in line:
		tmp = line.split('=')[0]
		f2.write(tmp+'= "'+ingr+'";\n')
	elif 'egress =' in line:
		tmp = line.split('=')[0]
		f2.write(tmp+'= "'+egr+'";\n')
	elif 'controllers =' in line:
		tmp = line.split('=')[0]
		f2.write(tmp+'= '+mem_controllers+';\n')
	elif '--qps-to-create' in line:
		tmp = line.split(' ')[0]
		f2.write(tmp+' '+num_server+' \\\n')
	elif '--num-threads' in line:
		tmp = line.split(' ')[0]
		f2.write(tmp+' '+num_server+' \\\n')
	elif 'send_in_loop' in line:
		tmp=line.split('=')[0]
		f2.write(tmp+'= '+send_in_loop+';\n')
	elif 'load_balance' in line:
		tmp=line.split('=')[0]
		f2.write(tmp+'= '+load_balance+';\n')
	elif 'load_dist' in line:
		tmp=line.split('=')[0]
		f2.write(tmp+'= '+load_dist+';\n')
	elif 'arrival_dist' in line:
		tmp=line.split('=')[0]
		f2.write(tmp+'= '+arrival_dist+';\n')
	elif 'num_keys' in line:
		tmp=line.split('=')[0]
		f2.write(tmp+'= '+num_keys+';\n')
	elif '--num-keys' in line:
		tmp=line.split(' ')[0]
		f2.write(tmp+' '+num_keys+' \\\n')
	elif 'ddio_ways' in line:
		tmp = line.split('=')[0]
		f2.write(tmp+'= '+str(ddio_ways)+';\n')
	#elif 'DDIOPart' in line:
	#	if ddio_ways > 0:
	#		f2.write(line)
	#	else:
	#		tmp=line.split('=')[0]
	#		f2.write(tmp+'= "LRUNoSh";\n')
	#	for i in range(2):
	#		line = f1.readline()
	#		if ddio_ways > 0:
	#			if 'ddio_ways' in line:
	#				tmp = line.split('=')[0]
	#				f2.write(tmp+'= '+str(ddio_ways)+';\n')
	#			else:
	#				f2.write(line)
	elif 'num_non_net_cores' in line:
		tmp = line.split('=')[0]
		f2.write(tmp+'= '+str(non_net_cores)+';\n')
	elif 'no_bw' in line:
		tmp = line.split('=')[0]
		f2.write(tmp+'= '+no_bw+';\n')	
	elif 'no_latency' in line:
		tmp = line.split('=')[0]
		f2.write(tmp+'= '+no_latency+';\n')	
	#elif 'controllerLatency' in line:
	#	if no_bw == 'true':
	#		f2.write(tmp+'= 150;\n')
	elif 'forced_packet_size' in line:
		tmp = line.split('=')[0]
		f2.write(tmp+'= '+request_size+';\n')
	elif 'recv_buf_pool_size' in line:
		tmp = line.split('=')[0]
		f2.write(tmp+'= '+recv_buf_pool_size+';\n')
	else:
		f2.write(line)
	line = f1.readline()
f1.close()
f2.close()

# launch the run, redirectung stdin and stderr to log files 
#os.system('./zsim conf.cfg 1> res.txt 2>app.txt')
#00os.system('./'+zsim_exec+' conf.cfg 2> err.txt')
#os.system('./zsim conf.cfg')
os.system('./zsim conf.cfg 1> res.txt 2>app.txt')
#os.system('../process_timestamps_al.py')
#os.system('cd ..')
