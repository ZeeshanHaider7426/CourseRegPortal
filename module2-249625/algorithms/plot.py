import csv
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

for name, ylabel in [("rr_vs_sjf", "avg completion time (units)"),
                     ("banker_vs_detection", "execution time (us)")]:
    with open(f"graphs/{name}.csv") as f:
        rows = list(csv.reader(f))
    x = [int(r[0]) for r in rows[1:]]
    plt.figure()
    for col in (1, 2):
        plt.plot(x, [float(r[col]) for r in rows[1:]], marker="o", label=rows[0][col])
    plt.xlabel(rows[0][0])
    plt.ylabel(ylabel)
    plt.legend()
    plt.savefig(f"graphs/{name}.png")
    print(f"saved graphs/{name}.png")
