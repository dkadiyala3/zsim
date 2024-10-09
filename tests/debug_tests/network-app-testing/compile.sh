#! /bin/bash

rm -rf pointer_chaser nic_egress_proxy_app nic_proxy_app mlp1_pointer_chaser

g++ -O3 -Wall -std=c++11 pointer_chaser.cpp zsim_nic_defines.cpp -o pointer_chaser
g++ -O3 -Wall -std=c++11 mlp1_pointer_chaser.cpp zsim_nic_defines.cpp -o mlp1_pointer_chaser
g++ -O0 -Wall -std=c++11 nic_egress_proxy_app.cpp zsim_nic_defines.cpp -o nic_egress_proxy_app
g++ -O0 -Wall -std=c++11 nic_proxy_app.cpp zsim_nic_defines.cpp -o nic_proxy_app

