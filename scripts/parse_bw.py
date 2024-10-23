#!/usr/bin/python3
import json

bandwidth_values = []
# Function to fix basic JSON formatting issues
def fix_json_format(content):
    # Remove trailing commas that could appear at the end of the list
    content = content.strip().rstrip(',')

    # Add missing closing bracket if it's missing
    if not content.endswith(']'):
        content += ']'

    return content

# Function to read JSON file and compute the average of average_bandwidth
def compute_average_bandwidth(json_file):

    global bandwidth_values

    # Read the JSON file
    with open(json_file, 'r') as file:
        content = file.read()

    # Fix the formatting issues if any
    fixed_content = fix_json_format(content)

    # Parse the fixed content as JSON
    try:
        data = json.loads(fixed_content)
    except json.JSONDecodeError as e:
        print(f"Error parsing JSON: {e}")
        return None

    # Extract the values of "average_bandwidth" if the key exists
    bandwidth_values = [item["average_bandwidth"] for item in data if "average_bandwidth" in item]

    # Calculate the average of extracted values, handle if there are no valid entries
    if bandwidth_values:
        average_bandwidth = sum(bandwidth_values) / len(bandwidth_values)
        return average_bandwidth
    else:
        print("No 'average_bandwidth' values found in the data.")
        return None

# Specify the path to your JSON file
json_file = 'DDR5_baselineepoch.json'

# Call the function and print the result
avg_bandwidth = compute_average_bandwidth(json_file)

for bandwidth in bandwidth_values:
    print(f"Bandwidth : {bandwidth:3.4f}")

if avg_bandwidth is not None:
    print(f"Average of average_bandwidth: {avg_bandwidth:3.4f} GB/s")

