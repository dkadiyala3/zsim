import pandas as pd
import matplotlib.pyplot as plt
import numpy as np

# Load tab-separated data
file_name = "input.tsv"
df = pd.read_csv(file_name, delimiter="\t")

# Replace invalid entries
df.replace(["#VALUE!", "NILL"], 0, inplace=True)
df.fillna(0, inplace=True)

# Convert columns to float
columns_to_convert = [
    "AMAT(DDR)", "AMAT(CXL)", "AMAT(AGG)", "AMAT-RX(interface)",
    "AMAT-TX(interface)", "IPC", "DDR-STD-DEV", "CXL-STD-DEV", "AGG-STD-DEV"
]
df[columns_to_convert] = df[columns_to_convert].astype(float)

# Combined x-axis labels
df["Label"] = df["DDR"].astype(str) + "_" + df["CXL"].astype(str)

# Setup
fig, ax1 = plt.subplots(figsize=(12, 4))
bar_width = 0.35
x = np.arange(len(df)) * 1.5

# Plot AMAT(DDR) with error bars
#bar_ddr = ax1.bar(
#    x - bar_width, df["AMAT(DDR)"], width=bar_width,
#    yerr=df["DDR-STD-DEV"], capsize=4,
#    label="AMAT(DDR)", color="#EEEEEE", edgecolor='black', alpha=0.8
#)
bar_ddr = ax1.bar(
    x - bar_width, df["AMAT(DDR)"], width=bar_width, hatch='..',
    label="AMAT(DDR)", color="#F8F9FA", edgecolor='black', alpha=0.8
)

# Plot stacked AMAT(CXL) with error bar on bottom layer
#bar_cxl = ax1.bar(
#    x, df["AMAT(CXL)"], width=bar_width,
#    yerr=df["CXL-STD-DEV"], capsize=4,
#    label="AMAT(CXL)", color="#BFBCBC", alpha=0.8
#)
bar_cxl = ax1.bar(
    x, df["AMAT(CXL)"], width=bar_width,
    label="AMAT(CXL)", color="#CED4DA", alpha=0.8
)

bar_rx = ax1.bar(
    x, df["AMAT-RX(interface)"], width=bar_width,
    bottom=df["AMAT(CXL)"],
    label="AMAT(RX)", color="#909090", alpha=0.8
)
bar_tx = ax1.bar(
    x, df["AMAT-TX(interface)"], width=bar_width,
    bottom=df["AMAT(CXL)"] + df["AMAT-RX(interface)"],
    label="AMAT(TX)", color="#343A40", alpha=0.8
)

#Plot AMAT-AGG with error bars
bar_agg = ax1.bar(
    x + bar_width, df["AMAT(AGG)"], width=bar_width, edgecolor='black',
    yerr=df["AGG-STD-DEV"], capsize=4,
    label="AMAT(AGG)", color="#F8F9FA", alpha=0.8
)



# Plot IPC line
ax2 = ax1.twinx()
ax2.plot(x, df["IPC"], marker="o", linestyle="-", color="#E41A1C", label="IPC", linewidth=2)

# Axes and labels
ax1.set_xlabel("%DDR to %CXL", fontsize=14, labelpad=10)
ax1.set_ylabel("Average LLC Miss\nLatency (ns)", fontsize=14)
ax2.set_ylabel("IPC", fontsize=14, labelpad=10)

# X-ticks
ax1.set_xticks(x)
ax1.set_xticklabels(df["Label"], rotation=45, ha='right', fontsize=11)
ax1.set_xlim(-0.7, (len(df) - 1) * 1.5 + 0.7)
ax1.set_ylim(0, max(df["AMAT(AGG)"] + df["AGG-STD-DEV"]) * 1.1)
# ax1.set_ylim(0, 140)
ax2.set_ylim(0, 0.6)
ax1.tick_params(axis='y', labelsize=12)
ax2.tick_params(axis='y', labelsize=12)

# Grid
ax1.grid(axis="y", linestyle="--", alpha=0.5)

# Legends
handles1, labels1 = ax1.get_legend_handles_labels()
handles2, labels2 = ax2.get_legend_handles_labels()
ax1.legend(handles1 + handles2, labels1 + labels2,
           loc="center", bbox_to_anchor=(0.5, 0.90), ncol = 6, fontsize=10)

# Title and layout
plt.title("moses | weighted-page | CXL Peak BW = 100% of DDR5 BW | CXL RT = 50ns")
plt.tight_layout()
plt.show()