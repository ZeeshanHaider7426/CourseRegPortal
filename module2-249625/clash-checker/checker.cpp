// Member 2: Timetable Clash Checker
// M1 fork+exec clash worker, M2 pipes+FIFOs, M3 SIGINT/SIGCHLD/SIGALRM,
// M4 update thread with custom stack, M5 semaphores + mutex.
#include "../../app/common/messages.hpp"
#include "../../app/common/fifo.hpp"
#include "../../app/common/paths.hpp"

#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <map>
#include <poll.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace {
const char* ackFifo = "/tmp/regportal/allocation_ack.fifo";
constexpr int MAX_SLOTS = 32;

volatile sig_atomic_t stopFlag = 0;
volatile sig_atomic_t childFlag = 0;
volatile sig_atomic_t timedOut = 0;

void onSignal(int sig) {
    if (sig == SIGCHLD) childFlag = 1;
    else if (sig == SIGALRM) timedOut = 1;
    else stopFlag = 1;
}

struct ScanJob {                        // sent to the worker through a pipe
    AllocationResult incoming;
    int count;
    AllocationResult existing[MAX_SLOTS];
};

pthread_mutex_t tableMutex = PTHREAD_MUTEX_INITIALIZER;
std::map<int, std::vector<AllocationResult>> schedules;   // shared records
AllocationResult pending{};
sem_t updateReady, updateDone;
volatile sig_atomic_t updaterStop = 0;

void* timetableUpdater(void*) {
    while (true) {
        while (sem_wait(&updateReady) == -1 && errno == EINTR) {}
        if (updaterStop) break;
        pthread_mutex_lock(&tableMutex);
        auto& list = schedules[pending.request.studentId];
        list.push_back(pending);
        std::cout << "[CHECKER] timetable of " << pending.request.studentId << ':';
        for (const auto& s : list) {
            std::cout << " course " << s.request.courseId << " (day " << s.day << ", "
                      << s.startMinute << '-' << s.endMinute << ")";
        }
        std::cout << std::endl;
        pthread_mutex_unlock(&tableMutex);
        sem_post(&updateDone);
    }
    return nullptr;
}

// Child process: returns the clashing course ID, or 0 if there is none.
int workerMain() {
    signal(SIGINT, SIG_IGN);
    ScanJob job{};
    while (readFull(STDIN_FILENO, &job, sizeof(job))) {
        int clash = 0;
        const auto& a = job.incoming;
        for (int i = 0; i < job.count; ++i) {
            const auto& b = job.existing[i];
            if (a.day == b.day && b.startMinute < a.endMinute && a.startMinute < b.endMinute) {
                clash = b.request.courseId;
                break;
            }
        }
        if (!writeFull(STDOUT_FILENO, &clash, sizeof(clash))) return 1;
    }
    return 0;
}

struct Worker { pid_t pid = -1; int toChild = -1; int fromChild = -1; };

bool startWorker(Worker& w) {
    int in[2], out[2];
    if (pipe2(in, O_CLOEXEC) == -1) return false;
    if (pipe2(out, O_CLOEXEC) == -1) { close(in[0]); close(in[1]); return false; }
    w.pid = fork();
    if (w.pid == 0) {
        dup2(in[0], STDIN_FILENO);
        dup2(out[1], STDOUT_FILENO);
        execl("/proc/self/exe", "clash_worker", "--worker", static_cast<char*>(nullptr));
        _exit(127);
    }
    close(in[0]);
    close(out[1]);
    if (w.pid < 0) { close(in[1]); close(out[0]); return false; }
    w.toChild = in[1];
    w.fromChild = out[0];
    std::cout << "[CHECKER] clash worker started, pid " << w.pid << std::endl;
    return true;
}

void stopWorker(Worker& w, bool force) {
    if (force) kill(w.pid, SIGKILL);
    close(w.toChild);
    close(w.fromChild);
    while (waitpid(w.pid, nullptr, 0) == -1 && errno == EINTR) {}
}

bool waitReadable(int fd, int ms) {
    pollfd p{fd, POLLIN, 0};
    return poll(&p, 1, ms) > 0 && (p.revents & POLLIN);
}
} // namespace

int main(int argc, char* argv[]) {
    if (argc > 1 && std::strcmp(argv[1], "--worker") == 0) return workerMain();

    struct sigaction sa{};
    sa.sa_handler = onSignal;
    sigemptyset(&sa.sa_mask);
    for (int sig : {SIGINT, SIGTERM, SIGCHLD, SIGALRM}) sigaction(sig, &sa, nullptr);
    signal(SIGPIPE, SIG_IGN);

    for (const char* path : {Paths::allocationFifo, Paths::clashFifo, ackFifo}) {
        if (!createFifo(path)) return 1;
    }
    int inFd = open(Paths::allocationFifo, O_RDWR | O_CLOEXEC);
    int outFd = open(Paths::clashFifo, O_RDWR | O_CLOEXEC);
    int ackFd = open(ackFifo, O_RDWR | O_CLOEXEC);
    if (inFd < 0 || outFd < 0 || ackFd < 0) return 1;

    sem_init(&updateReady, 0, 0);
    sem_init(&updateDone, 0, 0);
    Worker worker;
    if (!startWorker(worker)) return 1;

    sigset_t block, old;
    sigemptyset(&block);
    for (int sig : {SIGINT, SIGTERM, SIGCHLD, SIGALRM}) sigaddset(&block, sig);
    pthread_sigmask(SIG_BLOCK, &block, &old);
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 256 * 1024);
    pthread_t updater;
    int rc = pthread_create(&updater, &attr, timetableUpdater, nullptr);
    pthread_attr_destroy(&attr);
    pthread_sigmask(SIG_SETMASK, &old, nullptr);
    if (rc != 0) return 1;

    while (!stopFlag) {
        if (childFlag) {
            childFlag = 0;
            if (waitpid(worker.pid, nullptr, WNOHANG) == worker.pid) {
                std::cerr << "[CHECKER] worker died, reaped; restarting\n";
                close(worker.toChild);
                close(worker.fromChild);
                if (!startWorker(worker)) break;
            }
        }
        if (!waitReadable(inFd, 200)) continue;

        AllocationResult alloc{};
        if (!readFull(inFd, &alloc, sizeof(alloc))) break;

        ClashResult reply{};
        reply.studentId = alloc.request.studentId;
        reply.courseId = alloc.request.courseId;
        reply.day = alloc.day;
        reply.startMinute = alloc.startMinute;
        reply.endMinute = alloc.endMinute;
        reply.status = alloc.status;

        if (alloc.status == RegistrationStatus::ALLOCATED) {
            ScanJob job{};
            job.incoming = alloc;
            pthread_mutex_lock(&tableMutex);
            const auto& list = schedules[reply.studentId];
            bool tooMany = list.size() >= MAX_SLOTS;
            for (size_t i = 0; i < list.size() && i < MAX_SLOTS; ++i) job.existing[job.count++] = list[i];
            pthread_mutex_unlock(&tableMutex);

            int clash = 0;
            bool ok = false;
            timedOut = 0;
            alarm(2);                   // SIGALRM ends a stuck scan
            if (!tooMany && writeFull(worker.toChild, &job, sizeof(job))) {
                while (!timedOut && !ok) {
                    if (waitReadable(worker.fromChild, 100))
                        ok = readFull(worker.fromChild, &clash, sizeof(clash));
                }
            }
            alarm(0);

            if (!ok) {
                std::cerr << "[CHECKER] scan failed or timed out\n";
                reply.status = RegistrationStatus::ERROR;
                stopWorker(worker, true);
                childFlag = 0;
                if (!startWorker(worker)) break;
            } else if (clash != 0) {
                reply.status = RegistrationStatus::CONFLICT;
                reply.conflictingCourseId = clash;
                std::cout << "[CHECKER] course " << reply.courseId << " clashes with " << clash << std::endl;
            } else {
                reply.status = RegistrationStatus::REGISTERED;
                pending = alloc;
                sem_post(&updateReady);
                while (sem_wait(&updateDone) == -1 && errno == EINTR) {}
            }
        }

        if (!writeFull(ackFd, &reply, sizeof(reply)) || !writeFull(outFd, &reply, sizeof(reply))) {
            std::cerr << "[CHECKER] IPC write failed\n";
        }
    }

    std::cout << "[CHECKER] shutting down\n";
    updaterStop = 1;
    sem_post(&updateReady);
    pthread_join(updater, nullptr);
    stopWorker(worker, false);
    close(inFd);
    close(outFd);
    close(ackFd);
    unlink(Paths::allocationFifo);
    unlink(Paths::clashFifo);
    sem_destroy(&updateReady);
    sem_destroy(&updateDone);
    return 0;
}
