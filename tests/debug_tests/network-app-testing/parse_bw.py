#! /usr/bin/python3
import json

bandwidth_values = []
read_latency_values = []
num_reads = []
num_writes = []
num_cycles = []
# Function to fix basic JSON formatting issues
def fix_json_format(content):
    # Remove trailing commas that could appear at the end of the list
    content = content.strip().rstrip(',')

    # Add missing closing bracket if it's missing
    if not content.endswith(']'):
        content += ']'

    return content

# Function to loads the json file into a structure
def load_json(json_file):
    # Read the JSON file
    with open(json_file, 'r') as file:
        content = file.read()

    # Fix the formatting issues if any
    fixed_content = fix_json_format(content)

    # Parse the fixed content as JSON
    try:
        data = json.loads(fixed_content)
        return data
    except json.JSONDecodeError as e:
        print(f"Error parsing JSON: {e}")
        return None

# Function to read JSON file and compute the average of average_bandwidth
def compute_average_bandwidth(data):
    global bandwidth_values

    # Extract the values of "average_bandwidth" if the key exists
    bandwidth_values = [item["average_bandwidth"] for item in data if "average_bandwidth" in item]

    # Calculate the average of extracted values, handle if there are no valid entries
    if bandwidth_values:
        average_bandwidth = sum(bandwidth_values) / len(bandwidth_values)
        return average_bandwidth
    else:
        print("No 'average_bandwidth' values found in the data.")
        return None
      
# Function to read JSON file and compute the average of average_bandwidth
def compute_average_read_latency(data):
    global read_latency_values

    # Extract the values of "average_bandwidth" if the key exists
    read_latency_values = [item["average_read_latency"] for item in data if "average_read_latency" in item]

    # Calculate the average of extracted values, handle if there are no valid entries
    if read_latency_values:
        average_read_latency = sum(read_latency_values) / len(read_latency_values)
        return average_read_latency
    else:
        print("No 'average_read_latency' values found in the data.")
        return None      
      
def compute_total_reads(data): 
    
    global num_reads
    
    # Extract the values of "num_reads_done" if the key exists
    num_reads = [item["num_reads_done"] for item in data if "num_reads_done" in item]

    # Calculate the average of extracted values, handle if there are no valid entries
    if num_reads:
        total_reads = sum(num_reads)
        return total_reads
    else:
        print("No 'num_reads_done' values found in the data.")
        return None
    
def compute_total_writes(data): 
    
    global num_writes
    
    # Extract the values of "num_reads_done" if the key exists
    num_writes = [item["num_writes_done"] for item in data if "num_writes_done" in item]

    # Calculate the average of extracted values, handle if there are no valid entries
    if num_writes:
        total_writes = sum(num_writes)
        return total_writes
    else:
        print("No 'num_writes_done' values found in the data.")
        return None
    
def compute_total_cycles(data): 
    
    global num_cycles
    
    # Extract the values of "num_reads_done" if the key exists
    num_cycles = [item["num_cycles"] for item in data if "num_cycles" in item]

    # Calculate the average of extracted values, handle if there are no valid entries
    if num_cycles:
        total_cycles = sum(num_cycles)
        return total_cycles
    else:
        print("No 'num_cycles' values found in the data.")
        return None  
    

# Specify the path to your JSON file
json_file = 'DDR5_baselineepoch.json'

# Call the function and print the result
data = load_json(json_file)
avg_bandwidth = compute_average_bandwidth(data)
avg_read_latency = compute_average_read_latency(data)

#for bandwidth in bandwidth_values:
#    print(f"Bandwidth : {bandwidth:3.4f}")

if avg_bandwidth is not None:
    print(f"Average of \"average_bandwidth\": {avg_bandwidth:3.4f} GB/s")

if avg_read_latency is not None:
    print(f"Average of \"avg_read_latency\": {round(avg_read_latency)} dram cycles")
    avg_read_latency_ns = round(avg_read_latency * 0.416)
    print(f"Average of \"avg_read_latency\": {avg_read_latency_ns} ns")
# -----
# call the function and print the result
total_reads = compute_total_reads(data)
if total_reads is not None:
    print(f"total dram reads: {total_reads}")
  
# call the function and print the result
total_writes = compute_total_reads(data)
if total_writes is not None:
    print(f"total dram reads: {total_writes}")   

# call the function and print the result
total_cycles = compute_total_cycles(data)
if total_cycles is not None:
    print(f"total dram cycles: {total_cycles}")
    
avg_read_bandwidth_calculated = (total_reads * (32/8) * 16)/(total_cycles * 0.416)
print(f"total calculated read bandwidth = {avg_read_bandwidth_calculated:3.4f} GB/s")   
