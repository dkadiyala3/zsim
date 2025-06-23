import pandas as pd
import matplotlib.pyplot as plt
import numpy as np

# Load tab-separated data
file_name = "input.tsv"
df = pd.read_csv(file_name, delimiter="\t")

# Replace invalid entries
df.replace(["#VALUE!", "NILL"], 0, inplace=True)
df.fillna(0, inplace=True)

# Convert relevant columns to float
columns_to_convert = [
    "AMAT(DDR)", "AMAT(CXL)", "AMAT-RX(interface)", "AMAT-TX(interface)", "IPC"
]
df[columns_to_convert] = df[columns_to_convert].astype(float)

# Create combined label for x-axis
df["Label"] = df["DDR"].astype(str) + "_" + df["CXL"].astype(str)

# Plot setup
fig, ax1 = plt.subplots(figsize=(14, 5))
bar_width = 0.4
x = np.arange(len(df))

# DDR AMAT bar
bar_ddr = ax1.bar(x - bar_width/2, df["AMAT(DDR)"], width=bar_width,
                  label="AMAT(DDR)", color="#984EA3", alpha=0.8)

# Stacked bar for CXL-related components
bar_cxl = ax1.bar(x + bar_width/2, df["AMAT(CXL)"], width=bar_width,
                  label="AMAT(CXL)", color="#E69F00", alpha=0.8)
bar_rx = ax1.bar(x + bar_width/2, df["AMAT-RX(interface)"], width=bar_width,
                 bottom=df["AMAT(CXL)"], label="AMAT(RX-Interface)", color="#009E73", alpha=0.8)
bar_tx = ax1.bar(x + bar_width/2, df["AMAT-TX(interface)"], width=bar_width,
                 bottom=df["AMAT(CXL)"] + df["AMAT-RX(interface)"],
                 label="AMAT(TX-Interface)", color="#56B4E9", alpha=0.8)

# IPC Line on right y-axis
ax2 = ax1.twinx()
ax2.plot(x, df["IPC"], marker="o", linestyle="-", color="#E41A1C", label="IPC", linewidth=2)

# Axis labels and limits
ax1.set_xlabel("%DDR_%CXL", fontsize=14, fontweight=2, labelpad=10)
ax1.set_ylabel("AMAT (Mem to LLC Latency in ns)", fontsize=14, fontweight=2)
ax2.set_ylabel("IPC", color="#E41A1C", fontsize=14, fontweight=2)

# Ticks and labels
ax1.set_xticks(x)
ax1.set_xticklabels(df["Label"], rotation=45, ha='right', fontsize=14)
#ax1.set_ylim(0, max((df["AMAT(DDR)"] + df["AMAT(CXL)"] + df["AMAT-RX(interface)"] + df["AMAT-TX(interface)"]).max() * 1.1, 300))
ax1.set_ylim(0,600)
ax2.set_ylim(0, 0.8)

ax1.tick_params(axis='y', labelsize=10)  # Left y-axis (AMAT)
ax2.tick_params(axis='y', labelsize=10)  # Right y-axis (IPC)

# Grid
ax2.grid(axis="y", linestyle="--", alpha=0.6)

# Legend from both axes
handles1, labels1 = ax1.get_legend_handles_labels()
handles2, labels2 = ax2.get_legend_handles_labels()
ax1.legend(handles1 + handles2, labels1 + labels2, loc="upper left", bbox_to_anchor=(1.05, 1), fontsize=10)

# Title and layout
plt.title("503.bwaves_r - AMAT VS IPC | CXL Peak BW = 40% of DDR5 BW")
plt.tight_layout()
plt.show()