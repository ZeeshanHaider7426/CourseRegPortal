// Member 1 experiment: FCFS vs non-preemptive Priority scheduling of requests.
// Assumption: priority 1 is served before 2, and 2 before 3.
#include <algorithm>
#include <fstream>
#include <iostream>
#include <random>
#include <vector>

struct Request { int arrival, service, priority; };

// Returns the average response time (finish - arrival) of priority-1 requests
// in 'high', and of all requests as the return value.
double simulate(const std::vector<Request>& r, bool usePriority, double& high) {
    std::vector<bool> done(r.size(), false);
    double total = 0, highTotal = 0;
    int time = 0, highCount = 0;
    for (size_t served = 0; served < r.size();) {
        int best = -1;
        for (size_t i = 0; i < r.size(); ++i) {     // r is in arrival order
            if (done[i] || r[i].arrival > time) continue;
            if (best < 0 || (usePriority && r[i].priority < r[best].priority)) best = i;
        }
        if (best < 0) { ++time; continue; }          // nothing has arrived yet
        time += r[best].service;
        done[best] = true;
        ++served;
        total += time - r[best].arrival;
        if (r[best].priority == 1) { highTotal += time - r[best].arrival; ++highCount; }
    }
    high = highCount ? highTotal / highCount : 0;
    return total / r.size();
}

int main() {
    std::ofstream csv("graphs/fcfs_vs_priority.csv");
    if (!csv) { std::cerr << "Run from the project root (graphs/ must exist)\n"; return 1; }
    csv << "requests,fcfs_all,priority_all,fcfs_high,priority_high\n";
    std::cout << "requests  FCFS(all)  Priority(all)  FCFS(P1)  Priority(P1)\n";

    std::mt19937 rng(249584);
    std::uniform_int_distribution<int> gap(0, 3), service(1, 6), priority(1, 3);
    for (int n : {10, 20, 40, 80, 160}) {
        std::vector<Request> r(n);
        int clock = 0;
        for (auto& q : r) {
            clock += gap(rng);
            q = {clock, service(rng), priority(rng)};
        }
        double fh = 0, ph = 0;
        double f = simulate(r, false, fh), p = simulate(r, true, ph);
        std::cout << n << "  " << f << "  " << p << "  " << fh << "  " << ph << '\n';
        csv << n << ',' << f << ',' << p << ',' << fh << ',' << ph << '\n';
    }
    std::cout << "\nSaved graphs/fcfs_vs_priority.csv\n";
}
