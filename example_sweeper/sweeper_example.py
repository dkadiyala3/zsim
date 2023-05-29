#!/usr/bin/env python3

import os
import shutil
import time
import psutil
import common_funcs

import argparse


# parse cmd args
parser = argparse.ArgumentParser()
parser.add_argument('--packet', type=str, default='1024')
parser.add_argument('--buffer', type=str, default='512')
args = parser.parse_args()

home='/nethome/mvemmou3'
out_base='/shared/INDIE'
base_dir = '/shared/INDIE'

bufs = [args.buffer]
packets = [args.packet]

conf = 'camera_ready/small_ddio_icelake.cfg'
#conf = 'small_ddio_icelake_infcache.cfg'


folders = ['ddio_ways_2']#,'ddio_ways_6','ddio_ways_12'] #ddio_no_lat'] #,,
ways = ['2']#,'6','12']

get = '5'
set = '95'

mem = '4'

for fld in folders:
    idx = folders.index(fld)
    w = ways[idx]

    for p in packets:
        for b in bufs:
            buf_size = int(b)*int(p)
            
            herd_exec = 'camera_ready_build_pack_'+p+'/herd'
            zsim_exec = 'camera_ready_build_ddio_'+p+'/opt/zsim'

            look_dir = base_dir+'/'+p+'pack_'+b+'recv/100000keys/zipf+poison/'+get+'get_'+set+'set/'+mem+'_mem_control' 
            out_dir = base_dir+'/'+p+'pack_'+b+'recv/100000keys/zipf+poison/'+get+'get_'+set+'set'

            out_dir = out_dir+'/'+mem+'_mem_control'
            
            if fld not in os.listdir(out_dir):
                os.mkdir(out_dir+'/'+fld)
            
            
            rates = os.listdir(look_dir + '/'+fld+'/0411')
            high = 0
            for r in rates:
                if '.' not in r:
                    if 'res.txt' in os.listdir(look_dir + '/'+fld+'/0411/'+r):
                        fp = open(look_dir + '/'+fld+'/0411/'+r+'/res.txt')
                        line = fp.readline()
                        while line:
                            if 'all packets received' in line:
                                high = max(int(r),high)
                                break
                            line = fp.readline()
                        fp.close()
                    else:
                        exit()
                        shutil.rmtree(look_dir + '/'+fld+'/0411/'+r)
            
            #if high == 0:
            #    print("ERROR "+out_dir +'/'+fld+'/0301')
            #else:
            if 1:
                if '0717' not in os.listdir(out_dir+'/'+fld):
                    os.mkdir(out_dir+'/'+fld+'/0717')
                out = out_dir+'/'+fld+'/0717'
                
                #common_funcs.command(out+'/0'+str(high),str(high),herd_exec,conf,str(buf_size),p,'llc','llc_non_inval',w,'95',zsim_exec,ardist='1',extra_opt='--mem_controllers=3')
                
                common_funcs.bin_search(high-5,high+5,high,max(1,high-10),high+15,out,herd_exec,conf,buf_size,p,'llc','llc_non_inval',w,set,zsim_exec,ardist='1',extra_opt='--mem_controllers='+mem)
                
                rates = os.listdir(out_dir + '/'+fld+'/0717')
                high = 0
                for r in rates:
                    if '.' not in r and 'res.txt' in os.listdir(out_dir+'/'+fld+'/0717/'+r):
                        print(high)
                        fp = open(out_dir+'/'+fld+'/0717/'+r+'/res.txt')
                        line = fp.readline()
                        while line:
                            if 'all packets received' in line:
                                high = max(int(r),high)
                                break
                            line = fp.readline()
                        fp.close()
                if high == 0:
                    print('ERROR')
                    exit()  
                #assert('run_success' not in os.listdir(out_dir + '/'+fld+'/0411/0'+str(high+1)))
                
                common_funcs.search_slo(high,out,herd_exec,conf,buf_size,p,'llc','llc_non_inval',w,set,zsim_exec,ardist='1',extra_opt='--mem_controllers='+mem)
 