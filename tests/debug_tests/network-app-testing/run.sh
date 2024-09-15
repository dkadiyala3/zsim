#! /bin/bash
./cleanup.sh
../../../build/opt/zsim ./standalone.cfg 2>&1 | tee run.log 
