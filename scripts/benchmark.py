#!/usr/bin/env python3
"""Deterministic scheduling/safety workloads; wall-clock timings, not OS scheduler measurements."""
import csv, time, random, statistics
from pathlib import Path
import matplotlib  # optional plotting dependency
matplotlib.use("Agg")
import matplotlib.pyplot as plt

def schedule(n, policy):
    rng = random.Random(42)
    jobs = [(i, rng.randint(1, 8), rng.randint(1, 5)) for i in range(n)]
    if policy == "Priority": jobs.sort(key=lambda j: -j[2])
    if policy == "SJF": jobs.sort(key=lambda j: j[1])
    remaining = {i: cost for i, cost, _ in jobs}
    clock = 0
    completion = []
    if policy == "RR":
        from collections import deque
        q = deque(i for i, _, _ in jobs)
        while q:
            i = q.popleft()
            quantum = min(2, remaining[i])
            clock += quantum
            remaining[i] -= quantum
            if remaining[i]: q.append(i)
            else: completion.append(clock)
    else:
        for i, cost, _ in jobs:
            clock += cost
            completion.append(clock)
    return statistics.mean(completion)

def banker(n):
    # Two resources; all claims are feasible, with a known safe order.
    available = [2, 2]
    alloc = [[1, 0] for _ in range(n)]
    need = [[1, 1] for _ in range(n)]
    done = set()
    while len(done) < n:
        progress = False
        for i in range(n):
            if i not in done and all(need[i][j] <= available[j] for j in range(2)):
                for j in range(2): available[j] += alloc[i][j]
                done.add(i)
                progress = True
        if not progress: return False
    return True

def detect(n):
    # Same resource snapshot, detection using outstanding requests.
    work = [2, 2]
    allocation = [[1, 0] for _ in range(n)]
    request = [[1, 1] for _ in range(n)]
    finished = [False] * n
    while True:
        changed = False
        for i in range(n):
            if not finished[i] and all(request[i][j] <= work[j] for j in range(2)):
                for j in range(2): work[j] += allocation[i][j]
                finished[i] = True
                changed = True
        if not changed: return not all(finished)

def measure(fn):
    samples = []
    for _ in range(15):
        t = time.perf_counter_ns()
        fn()
        samples.append((time.perf_counter_ns()-t)/1e6)
    return statistics.median(samples)

out = Path("results")
out.mkdir(exist_ok=True)
rows = []
for n in (10, 50, 100, 250, 500):
    for policy in ("FCFS", "Priority", "RR", "SJF"):
        rows.append((n, policy, measure(lambda: schedule(n, policy)), schedule(n, policy)))
    for name, fn in (("Banker", banker), ("Detection", detect)):
        rows.append((n, name, measure(lambda: fn(n)), ""))
with (out/"benchmarks.csv").open("w", newline="") as f:
    w=csv.writer(f); w.writerow(["requests", "algorithm", "median_runtime_ms", "mean_completion_model_units"]); w.writerows(rows)
for name, policies, col, ylabel in [
    ("scheduling_runtime", ["FCFS","Priority","RR","SJF"], 2, "Median simulation runtime (ms)"),
    ("scheduling_completion", ["FCFS","Priority","RR","SJF"], 3, "Mean completion (model units)"),
    ("safety_runtime", ["Banker","Detection"], 2, "Median runtime (ms)")]:
    plt.figure()
    for p in policies:
        r=[v for v in rows if v[1]==p]
        plt.plot([v[0] for v in r],[v[col] for v in r],marker="o",label=p)
    plt.xlabel("Number of requests / claims"); plt.ylabel(ylabel)
    plt.legend(); plt.tight_layout(); plt.savefig(out/(name+".png")); plt.close()
print("Wrote results/benchmarks.csv and three PNG graphs")
