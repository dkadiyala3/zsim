#! /usr/bin/python3
import json

'''
    This script parses the dramsim3 output json file to report the following items
        1. Average Bandwidth measured per sub-channel
        2. Average Read Latency measured per sub-channel
        3. Total number of DRAM reads measured per sub-channel
        4. Total number of DRAM writes measured per sub-channel
        5. Total number of DRAM cycles measured per sub-channel
        6. Calculated Read bandwidth measured per sub-channel 
        
    In addition to above also print the final summary for the memory controller.
'''

# Function to fix basic JSON formatting issues
def fix_json_format(content):
    content = content.strip().rstrip(',')
    if not content.endswith(']'):
        content += ']'
    return content

# Function to load the json file into a structure
def load_json(json_file):
    with open(json_file, 'r') as file:
        content = file.read()
    fixed_content = fix_json_format(content)
    try:
        data = json.loads(fixed_content)
        return data
    except json.JSONDecodeError as e:
        print(f"Error parsing JSON: {e}")
        return None

# Function to compute metrics for each sub channel in DDR5
def compute_channel_metrics(data):
    channels = {}
    
    # Extract metrics for each channel
    for item in data:
        channel_id = item.get("channel", 0)  # Default to channel 0 if not present
        if channel_id not in channels:
            channels[channel_id] = {
                "bandwidth": [],
                "read_latency": [],
                "num_reads": 0,
                "num_writes": 0,
                "num_cycles": 0
            }
        
        channels[channel_id]["bandwidth"].append(item.get("average_bandwidth", 0))
        channels[channel_id]["read_latency"].append(item.get("average_read_latency", 0))
        channels[channel_id]["num_reads"] += item.get("num_reads_done", 0)
        channels[channel_id]["num_writes"] += item.get("num_writes_done", 0)
        channels[channel_id]["num_cycles"] += item.get("num_cycles", 0)

    return channels

# Specify the path to your JSON file
json_file = 'DDR5_baselineepoch.json'

# Load the data
data = load_json(json_file)
if data:
    channel_metrics = compute_channel_metrics(data)

    # Initialize cumulative totals
    total_bandwidth = 0
    total_read_latency = 0
    total_reads = 0
    total_writes = 0
    total_cycles = 0

    # Report the metrics for each channel
    for channel_id, metrics in channel_metrics.items():
        avg_bandwidth = sum(metrics["bandwidth"]) / len(metrics["bandwidth"]) if metrics["bandwidth"] else 0
        avg_read_latency = sum(metrics["read_latency"]) / len(metrics["read_latency"]) if metrics["read_latency"] else 0
        
        print(f"Channel {channel_id}:")
        print(f"  Average Bandwidth: {avg_bandwidth:.4f} GB/s")
        print(f"  Average Read Latency: {round(avg_read_latency)} dram cycles")
        avg_read_latency_ns = round(avg_read_latency * 0.416)
        print(f"  Average Read Latency: {avg_read_latency_ns} ns")
        print(f"  Total DRAM Reads: {metrics['num_reads']}")
        print(f"  Total DRAM Writes: {metrics['num_writes']}")
        print(f"  Total DRAM Cycles: {metrics['num_cycles']}")
        
        if metrics['num_cycles'] > 0:
            avg_read_bandwidth_calculated = (metrics['num_reads'] * (32 / 8) * 16) / (metrics['num_cycles'] * 0.416)
            print(f"  Total Calculated Read Bandwidth: {avg_read_bandwidth_calculated:.4f} GB/s")
        
        # Update cumulative totals
        total_bandwidth += avg_bandwidth
        total_read_latency += avg_read_latency
        total_reads += metrics['num_reads']
        total_writes += metrics['num_writes']
        total_cycles += metrics['num_cycles']

        print()

    # Final summary
    print("Final Summary:")
    if total_reads > 0:
        # just return the sum of avg_bandwidth for both the sub-channels
        avg_total_bandwidth = total_bandwidth 
        print(f"  Cumulative Average Bandwidth: {avg_total_bandwidth:.4f} GB/s")
    else:
        print("  No reads to calculate bandwidth.")
    
    if total_cycles > 0:
        avg_total_cycles = round(total_cycles / len(channel_metrics))
        avg_total_read_latency = total_read_latency / len(channel_metrics)
        avg_total_read_latency_ns = round(avg_total_read_latency * 0.416)
        print(f"  Cumulative Average Read Latency: {round(avg_total_read_latency)} dram cycles")
        print(f"  Cumulative Average Read Latency: {avg_total_read_latency_ns} ns")

    print(f"  Total DRAM Reads: {total_reads}")
    print(f"  Total DRAM Writes: {total_writes}")
    print(f"  Total DRAM Cycles: {avg_total_cycles}")

    if total_cycles > 0:
        avg_read_bandwidth_calculated = (total_reads * (32 / 8) * 16) / (avg_total_cycles * 0.416)
        print(f"  Total Calculated Read Bandwidth: {avg_read_bandwidth_calculated:.4f} GB/s")

    print("");