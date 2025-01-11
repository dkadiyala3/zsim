#! /bin/bash
./generate_config_file.pl
echo " "
echo " "
echo " "
cp master_standalone.cfg standalone.cfg
echo " "
echo " "
echo " "
chmod 777 standalone.cfg
echo " "
echo " "
echo " "
cat procs.ext >> standalone.cfg
echo " "
echo " "
echo " "
./run.sh && ./extract.pl
