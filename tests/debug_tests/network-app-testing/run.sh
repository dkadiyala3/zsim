#! /bin/bash
./cleanup.sh
time ../../../build/opt/zsim ./standalone.cfg 2>&1 | tee run.log 
