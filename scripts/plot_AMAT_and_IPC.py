import pandas as pd
import matplotlib.pyplot as plt
import numpy as np

# Load data from tab-separated file
file_name = "input.tsv"  # Change this to your actual file name
df = pd.read_csv(file_name, delimiter="\t")

# Replace invalid entries with NaN and drop them
df.replace(["#VALUE!", "NILL"], 0, inplace=True)
df = df.dropna()

# Convert numeric columns
columns_to_convert = ["DDR", "CXL", "AMAT(DDR)", "AMAT(CXL)", "AMAT-RX(interface)", "IPC"]
df[columns_to_convert] = df[columns_to_convert].astype(float)

# Sort DDR in descending order for correct x-axis order
df = df.sort_values(by="DDR", ascending=False)

# Set up the figure and axis
fig, ax1 = plt.subplots(figsize=(10, 4))

# Bar width and positions
bar_width = 0.4
x = np.arange(len(df["DDR"]))

# Left Axis for AMAT
ax1.bar(x - bar_width/2, df["AMAT(DDR)"], width=bar_width, label="AMAT(DDR)", color="#377EB8", alpha=0.8)  # Blue
ax1.bar(x + bar_width/2, df["AMAT(CXL)"], width=bar_width, label="AMAT(CXL)", color="#E69F00", alpha=0.8)  # Orange
ax1.bar(x + bar_width/2, df["AMAT-RX(interface)"], width=bar_width, label="AMAT(RX-Interface)", color="#009E73", alpha=0.8, bottom=df["AMAT(CXL)"])  # Teal-Green (Stacked)

# Right Axis for IPC
ax2 = ax1.twinx()  # Create a twin axis for the IPC data
ax2.plot(x, df["IPC"], marker="o", linestyle="-", color="#E41A1C", label="IPC", linewidth=2)  # Dark Red

# Axis Labels
ax1.set_xlabel("DDR:CXL %", fontsize=14, fontweight=2)
ax1.set_ylabel("AMAT (Latency)", fontsize=14, fontweight=2)
ax2.set_ylabel("IPC", color="#E41A1C", fontsize=14, fontweight=2)

# X-axis ticks and labels (set from 100 to 0)
ax1.set_xticks(x)
ax1.set_xticklabels(df["DDR"].astype(int))
ax1.set_ylim(0, 1100)
ax2.set_ylim(0, 0.80)

# Grid - Only horizontal lines aligned with left (AMAT) axis
ax1.grid(axis="y", linestyle="--", alpha=0.6)

# Get legends from both axes
handles1, labels1 = ax1.get_legend_handles_labels()
handles2, labels2 = ax2.get_legend_handles_labels()

# Combine the handles and labels
handles = handles1 + handles2
labels = labels1 + labels2

# Create a combined legend outside of the plot area
ax1.legend(handles=handles, labels=labels, loc="upper left", bbox_to_anchor=(1.11, 1), fontsize=10)

# Title
plt.title("503.bwaves_r - CXL utilization: 100%")

# Adjust the layout to prevent clipping
plt.tight_layout()

# Show plot
plt.show()
print("Plot saved as output_plot.pdf")
