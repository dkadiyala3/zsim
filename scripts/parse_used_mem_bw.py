#!/usr/bin/python3

import csv
import numpy as np
import sys

def calculate_average_bw(file_path, skip_start_percentage=0, skip_end_percentage=0):
    # Read the CSV file
    data = []

    with open(file_path, mode='r') as file:
        reader = csv.reader(file)

        # Process each line in the file
        for row in file:
            # Skip lines starting with '#' unless they contain the header line
            if row.startswith("#") and "#mem-controller,reqType,#num-phases,avg-BW(GB/s)" not in row:
                continue

            # For the valid header or data lines, process them
            if row.startswith("#") or row.strip() == "":
                continue  # Skip empty lines or header lines

            # For valid data, process it
            columns = row.strip().split(',')
            if len(columns) != 4:
                continue  # Skip lines that don't have exactly 4 columns

            mem_controller, req_type, num_phases, avg_bw = int(columns[0]), int(columns[1]), int(columns[2]), float(columns[3])
            data.append([mem_controller, req_type, num_phases, avg_bw])

    # Convert to a numpy array for easy handling
    data = np.array(data)

    # Filter the data to only include total requests (reqType == 0)
    total_requests_data = data[data[:, 1] == 0]

    # Group the data by memory controller
    controllers = np.unique(total_requests_data[:, 0])

    result = {}

    for controller in controllers:
        controller_data = total_requests_data[total_requests_data[:, 0] == controller]

        # Number of phases for this controller
        total_phases = controller_data.shape[0]

        # Calculate the skip count based on the input percentage
        skip_start_count = int(total_phases * skip_start_percentage / 100)
        skip_end_count = int(total_phases * skip_end_percentage / 100)

        # Slice the data to remove the first and last X% phases
        filtered_data = controller_data[skip_start_count:total_phases - skip_end_count]

        # Calculate the average BW for this controller after skipping the specified phases
        avg_bw = np.mean(filtered_data[:, 3])
        result[controller] = avg_bw

    return result

if __name__ == "__main__":
    # Default values for skip percentages
    skip_start_percentage = 0
    skip_end_percentage = 0

    # Check if command-line arguments were passed
    if len(sys.argv) > 1:
        file_path = sys.argv[1]
    if len(sys.argv) > 2:
        skip_start_percentage = int(sys.argv[2])  # First argument: start skip percentage
    if len(sys.argv) > 3:
        skip_end_percentage = int(sys.argv[3])    # Second argument: end skip percentage

    # Example CSV file path (update this to the actual path of your CSV)
    #file_path = "used_memory_bandwidth.csv"

    avg_bw_result = calculate_average_bw(file_path, skip_start_percentage, skip_end_percentage)

    # Print out the result
    for controller, avg_bw in avg_bw_result.items():
        print(f"Memory Controller {controller} - Average BW: {avg_bw:.2f} GB/s")
