#include "log.hpp"
#include "paths.hpp"

#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>

namespace {
    std::mutex logMutex;
}

void writeLog(const std::string& module,
              const std::string& message)
{
    std::lock_guard<std::mutex> lock(logMutex);

    auto now = std::chrono::system_clock::now();
    std::time_t current =
        std::chrono::system_clock::to_time_t(now);

    std::tm local{};
    localtime_r(&current, &local);

    std::cout << "[" << std::put_time(&local, "%F %T")
              << "] " << module << ": "
              << message << std::endl;

    std::ofstream file(Paths::logFile, std::ios::app);

    if (!file) {
        std::cerr << "Cannot open log file\n";
        return;
    }

    file << "[" << std::put_time(&local, "%F %T")
         << "] " << module << ": "
         << message << '\n';
}
