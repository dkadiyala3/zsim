#!/bin/bash
set -x # Enable debugging mode to print each command before execution
rm -rf .sconsign.dblite # Remove the .sconsign.dblite file, which stores SCons state information for incremental builds


NUM_CORES=24

# Read the buildDir argument
# Parse command line arguments
while getopts "b:" opt; do
    case $opt in
        b) buildDir="$OPTARG" ;;  # Store the argument value in buildDir
        *) echo "Usage: $0 -b <buildDir>" >&2; exit 1 ;;  # Print usage message for invalid option
    esac
done

# Check if buildDir is empty or not set
if [ -n "$buildDir" ]; then # Fix: Check for non-empty value, using double quotes
	echo -e "\n-----------------------------------------------------------------------\n"
	echo -e "\tLaunching the command to compile zsim in build path ./${buildDir}/opt/ \n"
	echo -e "-----------------------------------------------------------------------\n"
	
	rm -rf $buildDir # Remove the specified build directory
	scons -j${NUM_CORES} --buildDir="$buildDir"

else
	echo -e "\n-----------------------------------------------------------------------\n"
	echo -e "\n\tLaunching the command to compile zsim in default build path ./build/opt/ \n"
	echo -e "-----------------------------------------------------------------------\n"
	
	rm -rf ./build/opt 
	scons -j${NUM_CORES}
fi

set +x # disable debugging mode
