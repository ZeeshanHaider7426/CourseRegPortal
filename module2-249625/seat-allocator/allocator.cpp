// Member 2: Seat Allocator
// M1 fork+exec seat worker, M2 pipes+FIFOs, M3 SIGINT/SIGCHLD/SIGUSR2,
// M4 monitor thread with custom stack, M5 seat semaphores + mutex.
#include "../../app/common/data.hpp"
#include "../../app/common/messages.hpp"
#include "../../app/common/fifo.hpp"
#include "../../app/common/paths.hpp"

#include <cerrno>
#include <csignal>
#include <cstring>
#include <deque>
#include <fcntl.h>
#include <iostream>
#include <map>
#include <poll.h>
#include <pthread.h>
#include <semaphore.h>
#include <set>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

namespace {
const char* ackFifo = "/tmp/regportal/allocation_ack.fifo";

volatile sig_atomic_t stopFlag = 0;
volatile sig_atomic_t childFlag = 0;
sem_t refreshSem;                       // wakes the monitor thread

void onSignal(int sig) {
    if (sig == SIGCHLD) childFlag = 1;
    else if (sig == SIGUSR2) sem_post(&refreshSem);   // async-signal-safe
    else stopFlag = 1;                                // SIGINT / SIGTERM
}

pthread_mutex_t stateMutex = PTHREAD_MUTEX_INITIALIZER;
std::map<int, sem_t> seats;             // one counting semaphore per course
std::map<int, std::deque<int>> waitlists;
std::set<std::pair<int, int>> registered;
volatile sig_atomic_t monitorStop = 0;

void* waitlistMonitor(void*) {
    while (true) {
        while (sem_wait(&refreshSem) == -1 && errno == EINTR) {}
        if (monitorStop) break;
        pthread_mutex_lock(&stateMutex);
        std::cout << "[ALLOCATOR] course: free seats | wait-list\n";
        for (auto& entry : seats) {
            int freeSeats = 0;
            sem_getvalue(&entry.second, &freeSeats);
            std::cout << "  " << entry.first << ": " << freeSeats << " |";
            for (int id : waitlists[entry.first]) std::cout << ' ' << id;
            std::cout << '\n';
        }
        std::cout << std::flush;
        pthread_mutex_unlock(&stateMutex);
    }
    return nullptr;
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
        execl("/proc/self/exe", "seat_worker", "--worker", static_cast<char*>(nullptr));
        _exit(127);
    }
    close(in[0]);
    close(out[1]);
    if (w.pid < 0) { close(in[1]); close(out[0]); return false; }
    w.toChild = in[1];
    w.fromChild = out[0];
    std::cout << "[ALLOCATOR] seat worker started, pid " << w.pid << std::endl;
    return true;
}

void closeWorker(Worker& w) {
    if (w.toChild >= 0) close(w.toChild);
    if (w.fromChild >= 0) close(w.fromChild);
    w.toChild = w.fromChild = -1;
}

// Child process: finds the course and its time slot.
int workerMain() {
    signal(SIGINT, SIG_IGN);            // exits when the parent closes the pipe
    auto courses = loadCourses("app/data/courses.csv");
    auto slots = loadTimetable("app/data/timetable.csv");
    RegistrationRequest req{};
    while (readFull(STDIN_FILENO, &req, sizeof(req))) {
        AllocationResult res{};
        res.request = req;
        res.status = RegistrationStatus::ERROR;
        for (const auto& c : courses) {
            if (c.id != req.courseId) continue;
            for (const auto& s : slots) {
                if (s.courseId != req.courseId) continue;
                res.day = s.day;
                res.startMinute = s.startMinute;
                res.endMinute = s.endMinute;
                res.status = RegistrationStatus::ALLOCATED;   // provisional
                break;
            }
        }
        if (!writeFull(STDOUT_FILENO, &res, sizeof(res))) return 1;
    }
    return 0;
}

bool waitReadable(int fd, int ms) {
    pollfd p{fd, POLLIN, 0};
    return poll(&p, 1, ms) > 0 && (p.revents & POLLIN);
}
} // namespace

int main(int argc, char* argv[]) {
    if (argc > 1 && std::strcmp(argv[1], "--worker") == 0) return workerMain();

    sem_init(&refreshSem, 0, 0);
    struct sigaction sa{};
    sa.sa_handler = onSignal;
    sigemptyset(&sa.sa_mask);
    for (int sig : {SIGINT, SIGTERM, SIGCHLD, SIGUSR2}) sigaction(sig, &sa, nullptr);
    signal(SIGPIPE, SIG_IGN);           // failed writes return an error instead

    for (const char* path : {Paths::registrationFifo, Paths::allocationFifo, ackFifo}) {
        if (!createFifo(path)) return 1;
    }
    int inFd = open(Paths::registrationFifo, O_RDWR | O_CLOEXEC);
    int outFd = open(Paths::allocationFifo, O_RDWR | O_CLOEXEC);
    int ackFd = open(ackFifo, O_RDWR | O_CLOEXEC);
    if (inFd < 0 || outFd < 0 || ackFd < 0) return 1;

    for (const auto& c : loadCourses("app/data/courses.csv")) {
        sem_init(&seats[c.id], 0, c.capacity);
    }

    Worker worker;
    if (!startWorker(worker)) return 1;

    // Monitor thread: custom stack size. Signals stay on the main thread.
    sigset_t block, old;
    sigemptyset(&block);
    for (int sig : {SIGINT, SIGTERM, SIGCHLD, SIGUSR2}) sigaddset(&block, sig);
    pthread_sigmask(SIG_BLOCK, &block, &old);
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 256 * 1024);
    pthread_t monitor;
    int rc = pthread_create(&monitor, &attr, waitlistMonitor, nullptr);
    pthread_attr_destroy(&attr);
    pthread_sigmask(SIG_SETMASK, &old, nullptr);
    if (rc != 0) return 1;

    while (!stopFlag) {
        if (childFlag) {
            childFlag = 0;
            int st = 0;
            if (waitpid(worker.pid, &st, WNOHANG) == worker.pid) {
                std::cerr << "[ALLOCATOR] worker died, reaped; restarting\n";
                closeWorker(worker);
                if (!startWorker(worker)) break;
            }
        }
        if (!waitReadable(inFd, 200)) continue;

        RegistrationRequest req{};
        if (!readFull(inFd, &req, sizeof(req))) break;

        AllocationResult res{};
        res.request = req;
        res.status = RegistrationStatus::ERROR;
        if (!writeFull(worker.toChild, &req, sizeof(req)) ||
            !waitReadable(worker.fromChild, 2000) ||
            !readFull(worker.fromChild, &res, sizeof(res))) {
            std::cerr << "[ALLOCATOR] worker pipe failed\n";
            res.request = req;
            res.status = RegistrationStatus::ERROR;
        }

        bool reserved = false;
        pthread_mutex_lock(&stateMutex);
        if (res.status == RegistrationStatus::ALLOCATED) {
            auto seat = seats.find(req.courseId);
            if (seat == seats.end() || registered.count({req.studentId, req.courseId})) {
                res.status = RegistrationStatus::ERROR;
            } else if (sem_trywait(&seat->second) == 0) {
                reserved = true;
            } else {
                auto& q = waitlists[req.courseId];
                bool queued = false;
                for (int id : q) queued = queued || id == req.studentId;
                if (!queued) q.push_back(req.studentId);
                res.status = RegistrationStatus::WAITLISTED;
            }
        }
        pthread_mutex_unlock(&stateMutex);

        ClashResult ack{};
        bool acked = false;
        if (!writeFull(outFd, &res, sizeof(res))) {
            std::cerr << "[ALLOCATOR] IPC write failed: " << std::strerror(errno) << '\n';
        } else {
            while (!acked && waitReadable(ackFd, 4000) && readFull(ackFd, &ack, sizeof(ack))) {
                acked = ack.studentId == req.studentId && ack.courseId == req.courseId;
            }
        }

        if (reserved) {                 // commit the seat or give it back
            pthread_mutex_lock(&stateMutex);
            if (acked && ack.status == RegistrationStatus::REGISTERED) {
                registered.insert({req.studentId, req.courseId});
            } else {
                sem_post(&seats[req.courseId]);
            }
            pthread_mutex_unlock(&stateMutex);
        }
        sem_post(&refreshSem);          // show the new seat table
    }

    std::cout << "[ALLOCATOR] shutting down\n";
    monitorStop = 1;
    sem_post(&refreshSem);
    pthread_join(monitor, nullptr);
    closeWorker(worker);                // worker sees EOF and exits
    while (waitpid(worker.pid, nullptr, 0) == -1 && errno == EINTR) {}
    close(inFd);
    close(outFd);
    close(ackFd);
    unlink(Paths::registrationFifo);
    unlink(ackFifo);
    for (auto& entry : seats) sem_destroy(&entry.second);
    sem_destroy(&refreshSem);
    return 0;
}
