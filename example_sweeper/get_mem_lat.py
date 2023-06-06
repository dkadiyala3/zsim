#!/usr/bin/env python3

import os
import sys 
import csv 
import math
import statistics
import numpy as np
from os.path import exists

f_mem_lat = open('mem_lats.csv','w')
wr_lat_total=0
rd_lat_total=0
rd_count=0
wr_count=0
evct_r_total = 0
evct_l_total = 0
ingr_total = 0
accesses=0

total_net_miss=0
total_net_hit=0
total_app_miss=0
total_app_hit=0
total_app_inval_miss=0
total_app_inval_hit=0

total_net_miss_nic_rb=0
total_net_miss_nic_lb=0
total_net_hit_nic_rb=0
total_net_hit_nic_lb=0

total_net_miss_core_rb=0
total_net_miss_core_lb=0
total_net_hit_core_rb=0
total_net_hit_core_lb=0

total_net_miss_core=0
total_net_hit_core=0

l3misses=0
l3hits=0

instrs = 0
cycles = 0
idx = 0

#sancheck counter
num_mem_con=0
num_llc_banks=0

#if exists('zsim.out'):
#    zsimout = open('zsim.out','r')
if exists('zsim_final.out'):
    zsimout = open('zsim_final.out','r')
    line = zsimout.readline()
    while line:
        if 'mem-' in line:
            rd=0
            wr=0
            rdlat=0
            wrlat=0
            num_mem_con+=1

            rdl=zsimout.readline()
            wrl=zsimout.readline()
            rdlatl=zsimout.readline()
            wrlatl=zsimout.readline()
            evicted_recvl=zsimout.readline()
            evicted_lbufl=zsimout.readline()
            ingr_getl=zsimout.readline()
            #total_accesses=zsimout.readline()
            if 'rd:' in rdl:
                rdl_tmp=rdl.split('rd: ')
                rdl_tmp2=rdl_tmp[1].split(' ')[0]
                #print(rdl_tmp2)
                rd = int(rdl_tmp2)
                if 'SAME' in rdl:
                    rd = 0
                #rd = int(rdl.split(' ')[1])
            else:
                print('expected "rd:" but not there\n')
            if 'wr:' in wrl:
                wr = int(wrl.split('wr: ')[1].split(' ')[0])
                if 'SAME' in wrl:
                    wr = 0
                #print(str(wr))
            else:
                print('expected "wr:" but not there\n')
            if 'rdlat:' in rdlatl:
                rdlat = int(rdlatl.split('rdlat: ')[1].split(' ')[0])
                if 'SAME' in rdlatl:
                    rdlat = 0
            else:
                print('expected "rdlat:" but not there\n')
            if 'wrlat:' in wrlatl:
                wrlat = int(wrlatl.split('wrlat: ')[1].split(' ')[0])
                if 'SAME' in wrlatl:
                    wrlat = 0
            else:
                print('expected "wrlat:" but not there\n')
            #if 'total_accesses:' in total_accesses:
            #    tac = int(total_accesses.split('total_accesses: ')[1].split(' ')[0])
            #    if 'SAME' in total_accesses:
            #        tac = 0
            #else:
            #    print('expected "total_accesses:" but not there\n')
            if 'recv_dirty_evict:' in evicted_recvl:
                evct_r = int(evicted_recvl.split(':')[1].split('#')[0].strip())
                if 'SAME' in evicted_recvl:
                    evct_r = 0

            if 'lbuf_dirty_evict:' in evicted_lbufl:
                evct_l = int(evicted_lbufl.split(':')[1].split('#')[0].strip())
                if 'SAME' in evicted_lbufl:
                    evct_l = 0

            if '' in ingr_getl:
                ingr = int(ingr_getl.split(':')[1].split('#')[0].strip())
                if 'SAME' in ingr_getl:
                    ingr = 0

            wr_lat_total += wrlat
            rd_lat_total += rdlat
            rd_count += rd
            wr_count += wr
            evct_r_total += evct_r
            evct_l_total += evct_l
            ingr_total += ingr
            accesses += (rd+wr)

        if 'l3-' in line:
            num_llc_banks+=1

            #while not 'netMiss_nic' in line:
            while not 'netMiss_core_lb' in line:
                line=zsimout.readline()
            if not 'netMiss_core_lb' in line:
                print('expected netMiss_nic_rb but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_net_miss += tmp2
            total_net_miss_core_lb += tmp2
            l3misses += tmp2

            line=zsimout.readline()
            if not 'netHit_core_lb' in line:
                print('expected netMiss_nic_rb but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_net_hit += tmp2
            total_net_hit_core_lb += tmp2
            l3hits += tmp2

            line=zsimout.readline()
            if not 'netMiss_core_rb' in line:
                print('expected netMiss_nic_rb but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_net_miss += tmp2
            total_net_miss_core_rb += tmp2
            l3misses += tmp2

            line=zsimout.readline()
            if not 'netHit_core_rb' in line:
                print('expected netMiss_nic_rb but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_net_hit += tmp2
            total_net_hit_core_rb += tmp2
            l3hits += tmp2

            line=zsimout.readline()
            if not 'netMiss_nic_lb' in line:
                print('expected netMiss_nic_rb but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_net_miss += tmp2
            total_net_miss_nic_lb += tmp2
            l3misses += tmp2

            line=zsimout.readline()
            if not 'netHit_nic_lb' in line:
                print('expected netMiss_nic_rb but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_net_hit += tmp2
            total_net_hit_nic_lb += tmp2
            l3hits += tmp2

            line=zsimout.readline()
            if not 'netMiss_nic_rb' in line:
                print('expected netMiss_nic_rb but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_net_miss += tmp2
            total_net_miss_nic_rb += tmp2
            l3misses += tmp2

            line=zsimout.readline()
            if not 'netHit_nic_rb' in line:
                print('expected netMiss_nic_rb but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_net_hit += tmp2
            total_net_hit_nic_rb += tmp2
            l3hits += tmp2

            

            line=zsimout.readline()
            if not 'appMiss' in line:
                print('expected appMiss but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_app_miss += tmp2
            l3misses += tmp2

            line=zsimout.readline()
            if not 'appHit' in line:
                print('expected apphit but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_app_hit += tmp2
                    
            line=zsimout.readline()
            if not 'appPutHit' in line:
                print('expected appInvalhit but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_app_inval_hit += tmp2

            line=zsimout.readline()
            if not 'appPutMiss' in line:
                print('expected appInvalMiss but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_app_inval_miss += tmp2
            l3misses += tmp2

        if 'OCore1-' in line:
            line = zsimout.readline()
            cycles += int(line.split(':')[1].split('#')[0].strip())
            line = zsimout.readline()
            line = zsimout.readline()
            instrs += int(line.split(':')[1].split('#')[0].strip())
            idx += 1


        line=zsimout.readline()

    zsimout.close()
    if(wr_count!=0):
        wr_lat_avg = wr_lat_total/wr_count
    else:
        print('no wr count logged')
        wr_lat_avg = 0
        
    if(rd_count!=0):
        rd_lat_avg = rd_lat_total/rd_count
    else:
        print('no rd count logged')
        rd_lat_avg = 0
    
    if total_net_hit + total_net_miss !=0:
        net_l3_miss_ratio = total_net_miss/(total_net_hit+total_net_miss)
    else:
        net_l3_miss_ratio = 0
    
    app_l3_miss_ratio = total_app_miss/(total_app_hit+total_app_miss)
    app_inval_l3_miss_ratio = total_app_inval_miss/(total_app_inval_miss+total_app_inval_hit)

    if total_net_hit_nic_rb + total_net_miss_nic_rb != 0:
        net_l3_miss_ratio_nic_rb = total_net_miss_nic_rb / (total_net_hit_nic_rb + total_net_miss_nic_rb)
    else:
        net_l3_miss_ratio_nic_rb = 0
    
    net_l3_miss_ratio_nic_lb = 0
    if((total_net_hit_nic_lb + total_net_miss_nic_lb)!=0):
        net_l3_miss_ratio_nic_lb = total_net_miss_nic_lb / (total_net_hit_nic_lb + total_net_miss_nic_lb)
    
    if total_net_hit_core_rb + total_net_miss_core_rb != 0:
        net_l3_miss_ratio_core_rb = total_net_miss_core_rb / (total_net_hit_core_rb + total_net_miss_core_rb)
    else:
        net_l3_miss_ratio_core_rb = 0
    
    net_l3_miss_ratio_core_lb = 0
    if((total_net_hit_core_lb + total_net_miss_core_lb)!=0):
        net_l3_miss_ratio_core_lb = total_net_miss_core_lb / (total_net_hit_core_lb + total_net_miss_core_lb)
    

    if total_net_hit_core + total_net_miss_core != 0:
        net_l3_miss_ratio_core = total_net_miss_core / (total_net_hit_core + total_net_miss_core)
    else:
        net_l3_miss_ratio_core = 0

    f_mem_lat.write('\nwr_lat_avg, '+str(wr_lat_avg)+',\n')
    f_mem_lat.write('rd_lat_avg, '+str(rd_lat_avg)+',\n')
    f_mem_lat.write('net_l3_miss_ratio, '+str(net_l3_miss_ratio)+',\n')
    f_mem_lat.write('net_l3_miss_count, '+str(total_net_miss)+',\n')
    f_mem_lat.write('net_l3_hit_count, '+str(total_net_hit)+',\n')
    
    f_mem_lat.write('\nnet_l3_miss_ratio_nic_rb, '+str(net_l3_miss_ratio_nic_rb)+',\n')
    f_mem_lat.write('net_l3_miss_count_nic_rb, '+str(total_net_miss_nic_rb)+',\n')
    f_mem_lat.write('net_l3_hit_count_nic_rb, '+str(total_net_hit_nic_rb)+',\n')
 
    f_mem_lat.write('\nnet_l3_miss_ratio_nic_lb, '+str(net_l3_miss_ratio_nic_lb)+',\n')
    f_mem_lat.write('net_l3_miss_count_nic_lb, '+str(total_net_miss_nic_lb)+',\n')
    f_mem_lat.write('net_l3_hit_count_nic_lb, '+str(total_net_hit_nic_lb)+',\n')
    
    f_mem_lat.write('\nnet_l3_miss_ratio_core_rb, '+str(net_l3_miss_ratio_core_rb)+',\n')
    f_mem_lat.write('net_l3_miss_count_core_rb, '+str(total_net_miss_core_rb)+',\n')
    f_mem_lat.write('net_l3_hit_count_core_rb, '+str(total_net_hit_core_rb)+',\n')
 
    f_mem_lat.write('\nnet_l3_miss_ratio_core_lb, '+str(net_l3_miss_ratio_core_lb)+',\n')
    f_mem_lat.write('net_l3_miss_count_core_lb, '+str(total_net_miss_core_lb)+',\n')
    f_mem_lat.write('net_l3_hit_count_core_lb, '+str(total_net_hit_core_lb)+',\n')

    f_mem_lat.write('\nnet_l3_miss_ratio_core, '+str(net_l3_miss_ratio_core)+',\n')
    f_mem_lat.write('net_l3_miss_count_core, '+str(total_net_miss_core)+',\n')
    f_mem_lat.write('net_l3_hit_count_core, '+str(total_net_hit_core)+',\n')
 
    f_mem_lat.write('app_l3_get_miss, '+str(total_app_miss)+',\n')
    f_mem_lat.write('app_l3_get_hit , '+str(total_app_hit)+',\n')
    
    f_mem_lat.write('app_l3_put_miss, '+str(total_app_inval_miss)+',\n')
    f_mem_lat.write('app_l3_put_hit , '+str(total_app_inval_hit)+',\n')

    f_mem_lat.write('l3misses ,    '+str(l3misses)+',\n')
    f_mem_lat.write('mem accesses ,'+str(accesses)+',\n')
    f_mem_lat.write('mem reads ,'+str(rd_count)+',\n')
    f_mem_lat.write('mem writes ,'+str(wr_count)+',\n')
    f_mem_lat.write('dirty evicted to mem recv lines ,'+str(evct_r_total)+',\n')
    f_mem_lat.write('dirty evicted to mem lbuf lines ,'+str(evct_l_total)+',\n')
    f_mem_lat.write('NIC ingr dma to memory ,'+str(ingr_total)+',\n')

    f_mem_lat.write('avg instructions per core, '+str(instrs/idx)+'\n')
    f_mem_lat.write('avg cycles per core, '+str(cycles/idx)+'\n')
 
    f_mem_lat.close()
    
    os.system('cat mem_lats.csv >> stat_summary.txt')

    print('num llc banks: '+(str(num_llc_banks)))
    print('num mem con: '+(str(num_mem_con)))

else:
    print('zsim_final.out not found\n')


'''
line=zsimout.readline()
            if not 'netMiss_nic_lb' in line:
                print('expected netMiss_nic_lb but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_net_miss += tmp2
            total_net_miss_nic_lb += tmp2
            l3misses += tmp2

            line=zsimout.readline()
            if not 'netMiss_core' in line:
                print('expected netMiss_core but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_net_miss += tmp2
            total_net_miss_core += tmp2
            l3misses += tmp2

            line=zsimout.readline()
            if not 'netHit_nic_rb' in line:
                print('expected netHit_nic_rb but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_net_hit += tmp2
            total_net_hit_nic_rb += tmp2

            line=zsimout.readline()
            if not 'netHit_nic_lb' in line:
                print('expected netHit_nic_lb but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_net_hit += tmp2
            total_net_hit_nic_lb += tmp2

            line=zsimout.readline()
            if not 'netHit_core' in line:
                print('expected netHit_core but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            if 'SAME' in line:
                tmp2=0
            total_net_hit += tmp2
            total_net_hit_core += tmp2
'''