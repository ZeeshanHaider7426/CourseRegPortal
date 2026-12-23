import csv
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

with open("graphs/fcfs_vs_priority.csv") as f:
    rows = list(csv.reader(f))
x = [int(r[0]) for r in rows[1:]]
for col in range(1, 5):
    plt.plot(x, [float(r[col]) for r in rows[1:]], marker="o", label=rows[0][col])
plt.xlabel("number of requests")
plt.ylabel("average response time (model units)")
plt.legend()
plt.savefig("graphs/fcfs_vs_priority.png")
print("saved graphs/fcfs_vs_priority.png")
