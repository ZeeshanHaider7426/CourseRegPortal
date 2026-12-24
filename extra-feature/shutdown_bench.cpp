// Experiment: process-group shutdown time against number of worker processes.
#include <chrono>
#include <csignal>
#include <fstream>
#include <iostream>
#include <sys/wait.h>
#include <unistd.h>

int main() {
    std::ofstream csv("graphs/shutdown_latency.csv");
    if (!csv) { std::cerr << "Run from the project root; graphs/ must exist\n"; return 1; }
    csv << "workers,latency_ms\n";
    signal(SIGINT, SIG_DFL);
    for (int n : {2, 4, 8, 16, 32, 64}) {
        double total = 0;
        for (int run = 0; run < 20; ++run) {
            pid_t group = 0;
            for (int i = 0; i < n; ++i) {
                pid_t pid = fork();
                if (pid < 0) return 1;
                if (pid == 0) { setpgid(0, group); for (;;) pause(); }
                setpgid(pid, group);             // set in both to avoid a race
                if (group == 0) group = pid;
            }
            auto begin = std::chrono::steady_clock::now();
            killpg(group, SIGINT);
            while (waitpid(-group, nullptr, 0) > 0) {}
            total += std::chrono::duration<double, std::milli>(
                         std::chrono::steady_clock::now() - begin).count();
        }
        std::cout << n << " workers: " << total / 20 << " ms\n";
        csv << n << ',' << total / 20 << '\n';
    }
}
