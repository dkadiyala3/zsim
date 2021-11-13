#!/usr/bin/env python3

import os
import sys 
import csv 
import math
import statistics
import numpy as np
from os.path import exists

f_means = open('means.csv','w')
f_90s   = open('ninety.csv','w')
f_95s   = open('95s.csv','w')
f_99s   = open('99s.csv','w')



#for dd in os.listdir('.'):
for jj in range(100,381,5):
    dd = '0'+str(jj)
    if exists(dd):
        os.chdir(dd)
        #os.system('../process_timestamps.py')
        if exists('stat_summary.txt'):
            stat_file = open('stat_summary.txt','r')
            line = stat_file.readline()
            while line:
                if 'avge2e' in line:
                    tmp = line.split(' ')[1]
                    f_means.write(dd+','+tmp)
                if '90%' in line:
                    tmp = line.split(' ')[1]
                    f_90s.write(dd+','+tmp)
                if '95%' in line:
                    tmp = line.split(' ')[1]
                    f_95s.write(dd+','+tmp)
                if '99%' in line:
                    tmp = line.split(' ')[1]
                    f_99s.write(dd+','+tmp)
                line=stat_file.readline()

            stat_file.close()
        os.chdir('..')

f_means.close()
f_90s.close()
f_95s.close()
f_99s.close()

