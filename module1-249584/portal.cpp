#include <iostream>
#include <fcntl.h>
#include <poll.h>
#include "../app/common/fifo.hpp"
#include "../app/common/paths.hpp"
#include <algorithm>
#include <ctime>
#include <csignal>
#include <cerrno>
#include <pthread.h>
#include <deque>
#include <semaphore.h>
#include <unistd.h>
#include <sys/wait.h>

#include "../app/common/data.hpp"
#include "../app/common/messages.hpp"

volatile sig_atomic_t interrupted = 0;
volatile sig_atomic_t childChanged = 0;
volatile sig_atomic_t requestReady = 0;

void signalHandler(int sig) {
    if (sig == SIGINT) interrupted = 1;
    if (sig == SIGCHLD) childChanged = 1;
    if (sig == SIGUSR1) requestReady = 1;
}

void setupSignals() {
    struct sigaction sa{};
    sa.sa_handler = signalHandler;
    sigemptyset(&sa.sa_mask);

    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGCHLD, &sa, nullptr);
    sigaction(SIGUSR1, &sa, nullptr);

    signal(SIGPIPE, SIG_IGN);
}

bool transfer(int fd, void* buffer, size_t size, bool writing) {
    char* p = static_cast<char*>(buffer);

    while (size > 0) {
        ssize_t n = writing
            ? write(fd, p, size)
            : read(fd, p, size);

        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;

        p += n;
        size -= n;
    }

    return true;
}

RegistrationStatus validateRequest(
    RegistrationRequest request,
    const char* coursesPath,
    const char* studentsPath
) {
    int inputPipe[2], outputPipe[2];

    if (pipe(inputPipe) == -1)
        return RegistrationStatus::ERROR;

    if (pipe(outputPipe) == -1) {
        close(inputPipe[0]);
        close(inputPipe[1]);
        return RegistrationStatus::ERROR;
    }

    pid_t pid = fork();

    if (pid == -1) {
        close(inputPipe[0]);
        close(inputPipe[1]);
        close(outputPipe[0]);
        close(outputPipe[1]);
        return RegistrationStatus::ERROR;
    }

    if (pid == 0) {
        sigset_t none;
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, nullptr);

        if (dup2(inputPipe[0], STDIN_FILENO) == -1 ||
            dup2(outputPipe[1], STDOUT_FILENO) == -1)
            _exit(1);

        close(inputPipe[0]);
        close(inputPipe[1]);
        close(outputPipe[0]);
        close(outputPipe[1]);

        execl("./build/validation_worker",
              "validation_worker",
              coursesPath, studentsPath,
              static_cast<char*>(nullptr));

        _exit(127);
    }

    close(inputPipe[0]);
    close(outputPipe[1]);

    bool sent = transfer(
        inputPipe[1], &request, sizeof(request), true);

    close(inputPipe[1]);

    RegistrationStatus status = RegistrationStatus::ERROR;

    bool received = transfer(
        outputPipe[0], &status, sizeof(status), false);

    close(outputPipe[0]);

    int childStatus = 0;
    pid_t result;

    do {
        result = waitpid(pid, &childStatus, 0);
    } while (result == -1 && errno == EINTR);

    if (!sent || !received || result == -1 ||
        !WIFEXITED(childStatus) ||
        WEXITSTATUS(childStatus) != 0) {
        return RegistrationStatus::ERROR;
    }

    return status;
}

// Shared between the main thread and the two module threads.
pthread_mutex_t queueMutex = PTHREAD_MUTEX_INITIALIZER;
std::deque<RegistrationRequest> requestQueue;                // protected by queueMutex
RegistrationStatus lastStatus = RegistrationStatus::ERROR;   // protected by queueMutex
unsigned completed = 0;                                      // protected by queueMutex
bool stopping = false;                                       // protected by queueMutex

sem_t requestsWaiting;   // counts queued requests
sem_t resultReady;       // validation finished
sem_t monitorWake;       // tells the monitor to report
sem_t monitorDone;       // detached threads cannot be joined

const char* coursesFile = nullptr;
const char* studentsFile = nullptr;

void semWait(sem_t& s) {
    while (sem_wait(&s) == -1 && errno == EINTR) {}
}

// Thread 1: takes requests from the queue and validates them.
void* validationThread(void*) {
    while (true) {
        semWait(requestsWaiting);

        pthread_mutex_lock(&queueMutex);
        if (stopping && requestQueue.empty()) {
            pthread_mutex_unlock(&queueMutex);
            break;
        }
        RegistrationRequest request = requestQueue.front();
        requestQueue.pop_front();
        pthread_mutex_unlock(&queueMutex);

        RegistrationStatus status =
            validateRequest(request, coursesFile, studentsFile);

        pthread_mutex_lock(&queueMutex);
        lastStatus = status;
        completed++;
        pthread_mutex_unlock(&queueMutex);

        sem_post(&resultReady);
    }
    return nullptr;
}

// Thread 2: created detached (non-default attribute).
void* requestMonitor(void*) {
    semWait(monitorWake);

    pthread_mutex_lock(&queueMutex);
    std::cout << "\nMonitor: " << completed
              << " requests processed" << std::endl;
    pthread_mutex_unlock(&queueMutex);

    sem_post(&monitorDone);
    return nullptr;
}

// Signals are blocked while creating threads, so only main handles them.
bool startThreads(pthread_t& validator) {
    sigset_t block, old;
    sigemptyset(&block);
    sigaddset(&block, SIGINT);
    sigaddset(&block, SIGCHLD);
    sigaddset(&block, SIGUSR1);
    pthread_sigmask(SIG_BLOCK, &block, &old);

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    pthread_t monitor;
    bool ok = pthread_create(&monitor, &attr, requestMonitor, nullptr) == 0 &&
              pthread_create(&validator, nullptr, validationThread, nullptr) == 0;
    pthread_attr_destroy(&attr);

    pthread_sigmask(SIG_SETMASK, &old, nullptr);
    return ok;
}

// One portal instance and one outstanding request at a time.
// Keep the reply FIFO open before sending to avoid a startup race.
bool exchangeRequest(const RegistrationRequest& request, ClashResult& reply) {
    if (!createFifo(Paths::registrationFifo) || !createFifo(Paths::clashFifo)) return false;
    int out=open(Paths::registrationFifo,O_RDWR|O_NONBLOCK);
    int in=open(Paths::clashFifo,O_RDWR|O_NONBLOCK);
    if (out<0 || in<0) { if(out>=0) close(out); if(in>=0) close(in); return false; }
    bool ok=writeFull(out,&request,sizeof request);
    if (ok) {
        pollfd fd{in,POLLIN,0};
        int n; do { n=poll(&fd,1,5000); } while(n<0 && errno==EINTR && !interrupted);
        ok=n>0 && (fd.revents&POLLIN) && readFull(in,&reply,sizeof reply);
    }
    close(out); close(in);
    return ok && reply.studentId==request.studentId && reply.courseId==request.courseId;
}

const char* statusName(RegistrationStatus s) {
    switch(s) {
    case RegistrationStatus::REGISTERED: return "REGISTERED";
    case RegistrationStatus::WAITLISTED: return "WAITLISTED";
    case RegistrationStatus::CONFLICT: return "CONFLICT";
    case RegistrationStatus::PENDING: return "PENDING";
    case RegistrationStatus::ALLOCATED: return "ALLOCATED";
    default: return "ERROR";
    }
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0]
                  << " <courses.csv> <students.csv>\n";
        return 1;
    }

    setupSignals();

    coursesFile = argv[1];
    studentsFile = argv[2];
    sem_init(&requestsWaiting, 0, 0);
    sem_init(&resultReady, 0, 0);
    sem_init(&monitorWake, 0, 0);
    sem_init(&monitorDone, 0, 0);

    pthread_t validator;
    if (!startThreads(validator)) {
        std::cerr << "Thread creation failed\n";
        return 1;
    }

    try {
        auto courses = loadCourses(argv[1]);
        auto students = loadStudents(argv[2]);

        std::cout << "===== STUDENT PORTAL =====\n";
        std::cout << "Courses loaded: " << courses.size() << '\n';
        std::cout << "Students loaded: " << students.size() << '\n';

        std::cout << "\nAvailable courses:\n";

        for (const auto& c : courses) {
            std::cout << c.id << " | " << c.code
                      << " | " << c.name << '\n';
        }

        while (!interrupted) {
            int studentId, courseId;

            std::cout << "\nEnter student ID (0 to exit): "
                      << std::flush;

            if (!(std::cin >> studentId) || studentId == 0)
                break;

            std::cout << "Enter course ID: " << std::flush;

            if (!(std::cin >> courseId))
                break;

            auto student = std::find_if(
                students.begin(), students.end(),
                [&](const Student& s) {
                    return s.id == studentId;
                });

            if (student == students.end()) {
                std::cout << "ERROR: Invalid student ID\n";
                continue;
            }

            RegistrationRequest request{};
            request.studentId = studentId;
            request.courseId = courseId;
            request.priority = student->priority;
            request.timestamp = std::time(nullptr);

            pthread_mutex_lock(&queueMutex);
            requestQueue.push_back(request);
            pthread_mutex_unlock(&queueMutex);
            sem_post(&requestsWaiting);
            semWait(resultReady);

            pthread_mutex_lock(&queueMutex);
            RegistrationStatus status = lastStatus;
            pthread_mutex_unlock(&queueMutex);

            if (interrupted) break;

            if (status == RegistrationStatus::PENDING) {
                raise(SIGUSR1);

                if (requestReady) {
                    std::cout << "SIGUSR1: Request validated\n";
                    requestReady = 0;
                }

                std::cout << "Registration request created\n";
                std::cout << "Student ID: " << request.studentId << '\n';
                std::cout << "Course ID: " << request.courseId << '\n';
                std::cout << "Priority: " << request.priority << '\n';
                ClashResult reply{};
                if (!exchangeRequest(request, reply)) {
                    std::cerr << "ERROR: Pipeline unavailable or timed out; restart all services before retrying\n";
                    break;
                }
                std::cout << "Status: " << statusName(reply.status) << '\n';
                if (reply.status == RegistrationStatus::CONFLICT)
                    std::cout << "Conflicting course: " << reply.conflictingCourseId << '\n';

            } else {
                std::cout << "ERROR: Validation failed\n";
            }

            if (childChanged) {
                std::cout << "SIGCHLD: Worker completed\n";
                childChanged = 0;
            }
        }

    } catch (const std::exception& e) {
        std::cerr << "Portal error: " << e.what() << '\n';
    }

    pthread_mutex_lock(&queueMutex);
    stopping = true;
    pthread_mutex_unlock(&queueMutex);
    sem_post(&requestsWaiting);
    pthread_join(validator, nullptr);

    sem_post(&monitorWake);
    semWait(monitorDone);

    sem_destroy(&requestsWaiting);
    sem_destroy(&resultReady);
    sem_destroy(&monitorWake);
    sem_destroy(&monitorDone);

    std::cout << "Student Portal stopped.\n";

    return 0;
}
