import csv
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

with open("graphs/shutdown_latency.csv") as f:
    rows = list(csv.reader(f))[1:]
plt.plot([int(r[0]) for r in rows], [float(r[1]) for r in rows], marker="o")
plt.xlabel("worker processes")
plt.ylabel("shutdown latency (ms)")
plt.savefig("graphs/shutdown_latency.png")
