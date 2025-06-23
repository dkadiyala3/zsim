#!/bin/bash

# Loop over all items in the current directory
for dir in */ ; do
    # Check if it's a directory and contains cleanup.sh
    if [[ -d "$dir" && -f "$dir/cleanup.sh" ]]; then
        echo "Running cleanup.sh in $dir"
        (
            cd "$dir" && bash cleanup.sh
        )
    else
        echo "Skipping $dir (no cleanup.sh)"
    fi
done
