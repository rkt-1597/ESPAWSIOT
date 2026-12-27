# Checks one file saved by check_data.py, and makes a graph of it.
# Use: python analyse_data.py <file.csv>
import csv
import sys

import matplotlib.pyplot as plt

file = sys.argv[1]
rows = list(csv.DictReader(open(file)))
serial = [int(r["serial"]) for r in rows]
time_us = [int(r["time_us"]) for r in rows]
delay = [float(r["delay_ms"]) for r in rows if r["delay_ms"]]     # Empty if the web page was not connected

# Gap between two readings which are one after the other
gaps = [(time_us[i], time_us[i] - time_us[i - 1]) for i in range(1, len(rows)) if serial[i] == serial[i - 1] + 1]

print("Readings received :", len(rows))
print("Missing           :", serial[-1] - serial[0] + 1 - len(rows))
print("IMU not replying  :", sum(r["acc_x"] == "---" for r in rows))
print("Gap               :", min(g for t, g in gaps), "to", max(g for t, g in gaps), "us")
print("Slowest reading   :", f"{max(delay)} ms" if delay else "not known, web page was not connected")
print("More than 1 second:", sum(d > 1000 for d in delay) if delay else "not known, web page was not connected")

# Graph: readings in each second, and the gaps
start = time_us[0]
second = [(t - start) // 1000000 for t in time_us]
count = [second.count(s) for s in range(second[-1])]

plt.subplot(2, 1, 1)
plt.plot(count)
plt.ylim(0, 600)
plt.ylabel("Readings per second")
plt.subplot(2, 1, 2)
plt.plot([(t - start) / 1000000 for t, g in gaps], [g / 1000 for t, g in gaps], ".", markersize=2)
plt.ylim(0, 4)
plt.ylabel("Gap (ms)")
plt.xlabel("Time (s)")
plt.savefig(file.replace(".csv", ".png"), dpi=150)
