#pragma once
#include <pthread.h>
#include <semaphore.h>
#include <functional>
#include <stdexcept>
#include <cerrno>
#include <exception>

// A bounded, custom-stack worker. Caller joins before reusing request data.
inline void runWorker(const std::function<void()>& job, sem_t& slots) {
    while (sem_wait(&slots) == -1) {
        if (errno != EINTR) throw std::runtime_error("sem_wait failed");
    }
    struct Work { const std::function<void()>& fn; std::exception_ptr error; } work{job, {}};
    pthread_attr_t attr;
    if (pthread_attr_init(&attr)) { sem_post(&slots); throw std::runtime_error("attr init"); }
    int rc = pthread_attr_setstacksize(&attr, 256 * 1024);
    pthread_t thread;
    if (!rc) rc = pthread_create(&thread, &attr, [](void* p)->void* {
        auto* w = static_cast<Work*>(p);
        try { w->fn(); } catch (...) { w->error = std::current_exception(); }
        return nullptr;
    }, &work);
    pthread_attr_destroy(&attr);
    if (rc) { sem_post(&slots); throw std::runtime_error("thread creation failed"); }
    pthread_join(thread, nullptr);
    sem_post(&slots);
    if (work.error) std::rethrow_exception(work.error);
}
