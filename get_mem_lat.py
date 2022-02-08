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

total_net_miss=0
total_net_hit=0
total_app_miss=0
total_app_hit=0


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

            rdl=zsimout.readline()
            wrl=zsimout.readline()
            rdlatl=zsimout.readline()
            wrlatl=zsimout.readline()
            if 'rd:' in rdl:
                rdl_tmp=rdl.split('rd: ')
                rdl_tmp2=rdl_tmp[1].split(' ')[0]
                #print(rdl_tmp2)
                rd = int(rdl_tmp2)
                #rd = int(rdl.split(' ')[1])
            else:
                print('expected "rd:" but not there\n')
            if 'wr:' in wrl:
                wr = int(wrl.split('wr: ')[1].split(' ')[0])
                #print(str(wr))
            else:
                print('expected "wr:" but not there\n')
            if 'rdlat:' in rdlatl:
                rdlat = int(rdlatl.split('rdlat: ')[1].split(' ')[0])
            else:
                print('expected "rdlat:" but not there\n')
            if 'wrlat:' in wrlatl:
                wrlat = int(wrlatl.split('wrlat: ')[1].split(' ')[0])
            else:
                print('expected "wrlat:" but not there\n')
            wr_lat_total += wrlat
            rd_lat_total += rdlat
            rd_count += rd
            wr_count += wr

        if 'l3-' in line:
            while not 'netMiss' in line:
                line=zsimout.readline()
            if not 'netMiss' in line:
                print('expected netMiss but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            total_net_miss += tmp2
            line=zsimout.readline()
            if not 'netHit' in line:
                print('expected netHit but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            total_net_hit += tmp2
            line=zsimout.readline()
            if not 'appMiss' in line:
                print('expected appMiss but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            total_app_miss += tmp2
            line=zsimout.readline()
            if not 'appHit' in line:
                print('expected apphit but didnt find\n')
            tmp1=line.split(': ')[1]
            tmp2=int(tmp1.split(' #')[0])
            total_app_hit += tmp2

        line=zsimout.readline()

    zsimout.close()
    wr_lat_avg = wr_lat_total/wr_count
    rd_lat_avg = rd_lat_total/rd_count
    net_l3_miss_ratio = total_net_miss/(total_net_hit+total_net_miss)
    app_l3_miss_ratio = total_app_miss/(total_app_hit+total_app_miss)

    f_mem_lat.write('wr_lat_avg, '+str(wr_lat_avg)+',\n')
    f_mem_lat.write('rd_lat_avg, '+str(rd_lat_avg)+',\n')
    f_mem_lat.write('net_l3_miss_ratio, '+str(net_l3_miss_ratio)+',\n')
    f_mem_lat.write('net_l3_miss_count, '+str(total_net_miss)+',\n')
    
 
    f_mem_lat.close()



else:
    print('zsim_final.out not found\n')

