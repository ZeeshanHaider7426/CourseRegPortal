// Member 2 experiments: Round Robin vs SJF, Banker's safety vs deadlock detection.
#include <algorithm>
#include <array>
#include <chrono>
#include <deque>
#include <fstream>
#include <iostream>
#include <numeric>
#include <random>
#include <vector>

// Average completion time (model units) for jobs that all arrive at time 0.
double roundRobin(std::vector<int> burst, int quantum) {
    std::deque<int> q;
    for (int i = 0; i < (int)burst.size(); ++i) q.push_back(i);
    double time = 0, total = 0;
    while (!q.empty()) {
        int i = q.front(); q.pop_front();
        int run = std::min(quantum, burst[i]);
        time += run; burst[i] -= run;
        if (burst[i] > 0) q.push_back(i); else total += time;
    }
    return total / burst.size();
}

double sjf(std::vector<int> burst) {
    std::sort(burst.begin(), burst.end());
    double time = 0, total = 0;
    for (int b : burst) { time += b; total += time; }
    return total / burst.size();
}

using Res = std::array<int, 2>;   // two resources: lab seats, lab PCs

// Banker's uses need = max - allocation. Detection uses the current request.
bool canAllFinish(const std::vector<Res>& alloc, const std::vector<Res>& want, Res work) {
    std::vector<bool> done(alloc.size(), false);
    bool progress = true;
    while (progress) {
        progress = false;
        for (size_t i = 0; i < alloc.size(); ++i) {
            if (done[i] || want[i][0] > work[0] || want[i][1] > work[1]) continue;
            work[0] += alloc[i][0]; work[1] += alloc[i][1];
            done[i] = progress = true;
        }
    }
    return std::all_of(done.begin(), done.end(), [](bool d) { return d; });
}

template <class F> double microseconds(F f) {
    volatile bool sink = false;
    auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 1000; ++i) sink = f();
    (void)sink;
    return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / 1000;
}

int main() {
    std::mt19937 rng(249625);
    std::uniform_int_distribution<int> burstDist(1, 10), resDist(0, 3);
    std::ofstream sched("graphs/rr_vs_sjf.csv"), safety("graphs/banker_vs_detection.csv");
    if (!sched || !safety) { std::cerr << "Run from the project root (graphs/ must exist)\n"; return 1; }
    sched << "requests,round_robin,sjf\n";
    safety << "claims,banker_us,detection_us\n";

    std::cout << "requests  RR(q=3)  SJF   (average completion time, model units)\n";
    for (int n : {10, 20, 40, 80, 160}) {
        std::vector<int> burst(n);
        for (int& b : burst) b = burstDist(rng);
        double rr = roundRobin(burst, 3), s = sjf(burst);
        std::cout << n << "  " << rr << "  " << s << '\n';
        sched << n << ',' << rr << ',' << s << '\n';
    }

    std::cout << "\nclaims  banker(us)  detection(us)  safe  deadlock-free\n";
    for (int n : {10, 20, 40, 80, 160}) {
        std::vector<Res> alloc(n), need(n), request(n);
        for (int i = 0; i < n; ++i) {
            alloc[i] = {resDist(rng), resDist(rng)};
            need[i] = {resDist(rng), resDist(rng)};
            request[i] = {need[i][0] / 2, need[i][1] / 2};
        }
        Res free{3, 3};
        double b = microseconds([&] { return canAllFinish(alloc, need, free); });
        double d = microseconds([&] { return canAllFinish(alloc, request, free); });
        std::cout << n << "  " << b << "  " << d << "  " << canAllFinish(alloc, need, free)
                  << "  " << canAllFinish(alloc, request, free) << '\n';
        safety << n << ',' << b << ',' << d << '\n';
    }
    std::cout << "\nCSV files written to graphs/\n";
}
