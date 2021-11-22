#!/usr/bin/env python3

import os
import sys 
import csv 
import math
import statistics
import numpy as np
from os.path import exists

#f_means = open('means.csv','w')
#f_90s   = open('ninety.csv','w')
#f_95s   = open('95s.csv','w')
#f_99s   = open('99s.csv','w')

f_mem_lat = open('mem_lats.csv','w')
wr_lat_total=0
rd_lat_total=0
rd_count=0
wr_count=0

if exists('zsim.out'):
    zsimout = open('zsim.out','r')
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

        line=zsimout.readline()

    zsimout.close()
    wr_lat_avg = wr_lat_total/wr_count
    rd_lat_avg = rd_lat_total/rd_count
    f_mem_lat.write('wr_lat_avg, '+str(wr_lat_avg)+',\n')
    f_mem_lat.write('rd_lat_avg, '+str(rd_lat_avg)+',\n')
    f_mem_lat.close()

else:
    print('zsim.out not found\n')

