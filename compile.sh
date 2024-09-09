#!/bin/bash
set -x
echo -e "\n\tLaunching the command to compile zsim\n"
rm -rf .sconsign.dblite && rm -rf ./build/opt && scons -j24
##rm -rf .sconsign.dblite && scons -j16
set +x
